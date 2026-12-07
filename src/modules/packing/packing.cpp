#include "packing.h"

#include <Arduino.h>

#include "config/machine_config.h"
#include "drivers/buzzer/buzzer.h"
#include "modules/bulk/bulk_mode.h"
#include "modules/console/console.h"
#include "modules/field_log/field_log.h"
#include "modules/persistence/persistence.h"
#include "modules/sampling/sampling.h"
#include "modules/scale/scale.h"

using weigh::PackEvent;
using weigh::PackState;
using weigh::Verdict;

namespace
{
weigh::PackCounter counter;
uint32_t revision = 0;
uint16_t entry = 0;

const char *verdict_name(Verdict v)
{
    switch (v)
    {
    case Verdict::CONFORME:
        return "CONFORM";
    case Verdict::FALTAN:
        return "MISSING";
    case Verdict::SOBRAN:
        return "EXTRA";
    case Verdict::DUDOSO:
        return "DOUBTFUL";
    default:
        return "INVALID";
    }
}

void sink(const weigh::Weighing &w, void *)
{
    field_log_package(w);
}

void signal_verdict(Verdict v)
{
    switch (v)
    {
    case Verdict::CONFORME:
        buzzer_play(2800, 60, 2);
        break;
    case Verdict::FALTAN:
    case Verdict::SOBRAN:
        buzzer_play(600, 250, 1);
        break;
    case Verdict::DUDOSO:
        buzzer_play(900, 100, 3);
        break;
    default:
        buzzer_play(350, 400, 1);
        break;
    }
}

void on_stable(float grams)
{
    const PackEvent ev = counter.on_stable(grams, scale_last_settle_ms());
    const weigh::Weighing &w = counter.last();
    switch (ev)
    {
    case PackEvent::NONE:
        return;
    case PackEvent::WEIGHED:
        signal_verdict(w.result.verdict);
        Console_Print(MSG_LOG, "PACK %u/%u: %.2f g -> %ld pcs %s (%.1f%%)", static_cast<unsigned>(w.package),
                      static_cast<unsigned>(w.attempt), static_cast<double>(w.net_g), static_cast<long>(w.result.k_hat),
                      verdict_name(w.result.verdict), w.result.p_k_hat * 100.0);
        break;
    case PackEvent::CLOSED:
        Console_Print(MSG_LOG, "PACK %u closed", static_cast<unsigned>(counter.package()));
        break;
    case PackEvent::VERIFY_REQUEST:
        entry = static_cast<uint16_t>(w.result.k_hat > 0 ? w.result.k_hat : counter.target());
        buzzer_play(1500, 80, 3);
        Console_Print(MSG_LOG, "PACK %u: count it by hand, then SET PACK 0 KREAL <n>",
                      static_cast<unsigned>(counter.package()));
        break;
    case PackEvent::SESSION_LOST:
        Console_Print(MSG_ERR, "PACK: sampling no longer finished, counting stopped");
        break;
    default:
        break;
    }
    revision++;
}
} // namespace

void packing_init(void)
{
    counter.set_sink(sink, nullptr);
    counter.seed(esp_random());
    packing_apply_config();
    scale_add_stable_listener(on_stable);
}

void packing_apply_config(void)
{
    const PackConfig &cfg = machine_config_get()->pack;
    weigh::VerifyConfig v;
    v.every = cfg.verify_every;
    v.boost_every = cfg.boost_every ? cfg.boost_every : 1;
    v.boost_span = cfg.boost_span;
    counter.set_verify(v);
}

bool packing_start(void)
{
    if (!counter.start(&sampling_session()))
        return false;
    bulk_stop();
    sampling_acknowledge(); // la pantalla del conteo sustituye al resultado del muestreo
    revision++;
    Console_Print(MSG_LOG, "PACK started: target %ld. Put an empty bag and tare (SET PACK 0 TARE 1)",
                  static_cast<long>(counter.target()));
    return true;
}

void packing_stop(void)
{
    if (counter.state() == PackState::IDLE)
        return;
    counter.stop();
    revision++;
    const weigh::PackStats &s = counter.stats();
    Console_Print(MSG_LOG, "PACK stopped: %u packages, %u conform, %u corrected, %u verified, %u mismatches",
                  static_cast<unsigned>(s.packages), static_cast<unsigned>(s.conform), static_cast<unsigned>(s.corrected),
                  static_cast<unsigned>(s.verified), static_cast<unsigned>(s.mismatches));
}

bool packing_tare_bag(void)
{
    const PackState st = counter.state();
    if (st != PackState::WAIT_BAG && st != PackState::EMPTY)
        return false;
    scale_tare();
    counter.bag_tared();
    buzzer_play(2000, 30, 2);
    revision++;
    return true;
}

void packing_entry_step(int32_t delta)
{
    int32_t v = static_cast<int32_t>(entry) + delta;
    if (v < 0)
        v = 0;
    if (v > 2000)
        v = 2000;
    entry = static_cast<uint16_t>(v);
    revision++;
}

uint16_t packing_entry(void)
{
    return entry;
}

bool packing_submit(uint16_t k_real)
{
    const weigh::Weighing w = counter.last();
    const PackEvent ev = counter.submit_k_real(k_real);
    if (ev == PackEvent::NONE)
        return false;
    revision++;
    if (ev == PackEvent::VERIFY_OK)
    {
        buzzer_play(2800, 60, 2);
        Console_Print(MSG_LOG, "PACK %u verified: %u pcs, OK", static_cast<unsigned>(w.package),
                      static_cast<unsigned>(k_real));
    }
    else
    {
        buzzer_play(400, 500, 2);
        Console_Print(MSG_ERR, "PACK %u verification FAILED: counted %u, calculated %ld (%s). Verifying 1/%u for %u packages",
                      static_cast<unsigned>(w.package), static_cast<unsigned>(k_real), static_cast<long>(w.result.k_hat),
                      verdict_name(w.result.verdict), static_cast<unsigned>(counter.verify_every_now()),
                      static_cast<unsigned>(counter.boost_left()));
    }
    return true;
}

const weigh::PackCounter &packing_counter(void)
{
    return counter;
}

bool packing_screen_wanted(void)
{
    return counter.state() != PackState::IDLE;
}

uint32_t packing_revision(void)
{
    return revision;
}

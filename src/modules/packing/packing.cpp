#include "packing.h"

#include <Arduino.h>

#include "config/machine_config.h"
#include "drivers/buzzer/buzzer.h"
#include "modules/bulk/bulk_mode.h"
#include "modules/clock/clock.h"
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

// Conteo en curso: lo que el resumen del lote toma del principio.
uint32_t start_ms = 0;
flog::LotSummary run;

// Pregunta del lote.
bool lot_pending = false;
flog::LotSummary lot;
uint16_t lot_entry = 0;
// Números de lote ya guardados (se leen una vez al preguntar).
uint8_t lot_used[(PACK_LOT_MAX + 1 + 7) / 8];

bool lot_used_get(uint16_t n) { return n <= PACK_LOT_MAX && (lot_used[n / 8] & (1u << (n % 8))); }
void lot_used_set(uint16_t n)
{
    if (n <= PACK_LOT_MAX)
        lot_used[n / 8] |= static_cast<uint8_t>(1u << (n % 8));
}

void load_used_lots(void)
{
    memset(lot_used, 0, sizeof(lot_used));
    flog::FieldRecorder *rec = field_log_recorder();
    if (!rec)
        return;
    const flog::RotatingLog &log = rec->log(flog::Table::LOTS);
    flog::LotRecord r;
    const uint32_t n = log.count();
    for (uint32_t i = 0; i < n; i++)
        if (log.read(i, &r))
            lot_used_set(r.lot);
}

uint16_t next_lot(void)
{
    uint16_t last = machine_config_get()->pack.last_lot;
    const uint16_t logged = field_log_last_lot();
    if (logged > last)
        last = logged;
    return last >= PACK_LOT_MAX ? 1 : static_cast<uint16_t>(last + 1);
}

// Al parar el conteo: con paquetes, el resumen queda esperando respuesta.
void open_lot_question(bool interrupted)
{
    const weigh::PackStats &st = counter.stats();
    if (st.packages == 0)
        return;
    lot = run;
    lot.end_epoch = clock_epoch();
    if (lot.start_epoch == 0 || lot.end_epoch == 0)
        lot.start_epoch = lot.end_epoch = 0; // sin reloj, sin fechas
    lot.duration_s = (millis() - start_ms + 500) / 1000;
    lot.interrupted = interrupted;
    lot.target = counter.target();
    lot.stats = st;
    lot_pending = true;
    load_used_lots();
    lot_entry = next_lot();
    Console_Print(MSG_LOG, "PACK lot: %u packages, %lu s. Save it: SET PACK 0 LOT <n> (proposed %04u), or LOT -1",
                  static_cast<unsigned>(st.packages), static_cast<unsigned long>(lot.duration_s),
                  static_cast<unsigned>(lot_entry));
}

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
        buzzer_ok();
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
        open_lot_question(true);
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
    if (lot_pending)
        return false;
    if (!counter.start(&sampling_session()))
        return false;
    // Lo que el lote toma del principio: hora, sesión y la muestra.
    const weigh::SampleSummary &m = sampling_session().metrics().summary;
    run = flog::LotSummary();
    run.session = field_log_session_id();
    run.start_epoch = clock_epoch();
    run.m = m.m;
    run.unit_g = m.mean_g;
    run.cv = m.cv;
    start_ms = millis();
    bulk_stop();
    revision++;
    Console_Print(MSG_LOG, "PACK started: target %ld. Put an empty bag and tare (SET PACK 0 TARE 1)",
                  static_cast<long>(counter.target()));
    return true;
}

void packing_stop(bool interrupted)
{
    if (counter.state() == PackState::IDLE)
        return;
    counter.stop();
    revision++;
    const weigh::PackStats &s = counter.stats();
    Console_Print(MSG_LOG, "PACK stopped: %u packages, %u conform, %u corrected, %u verified, %u mismatches",
                  static_cast<unsigned>(s.packages), static_cast<unsigned>(s.conform), static_cast<unsigned>(s.corrected),
                  static_cast<unsigned>(s.verified), static_cast<unsigned>(s.mismatches));
    open_lot_question(interrupted);
}

bool packing_lot_pending(void)
{
    return lot_pending;
}

uint16_t packing_lot_entry(void)
{
    return lot_entry;
}

void packing_lot_step(int32_t delta)
{
    int32_t v = static_cast<int32_t>(lot_entry) + delta;
    if (v < 0)
        v = 0;
    if (v > PACK_LOT_MAX)
        v = PACK_LOT_MAX;
    lot_entry = static_cast<uint16_t>(v);
    revision++;
}

bool packing_lot_repeated(void)
{
    return lot_pending && lot_used_get(lot_entry);
}

bool packing_lot_has_clock(void)
{
    return lot.end_epoch != 0;
}

uint16_t packing_lot_packages(void)
{
    return lot.stats.packages;
}

float packing_lot_mean_g(void)
{
    return static_cast<float>(lot.stats.weight_mean_g());
}

bool packing_lot_answer(int32_t number)
{
    if (!lot_pending)
        return false;
    lot_pending = false;
    revision++;
    if (number < 0)
    {
        Console_Print(MSG_LOG, "PACK lot not saved");
        return true;
    }
    lot.lot = static_cast<uint16_t>(number > PACK_LOT_MAX ? PACK_LOT_MAX : number);
    if (!field_log_lot(lot))
    {
        Console_Print(MSG_ERR, "PACK lot %04u NOT saved (field log not available)", static_cast<unsigned>(lot.lot));
        return true;
    }
    machine_config_edit()->pack.last_lot = lot.lot;
    machine_config_save();
    buzzer_ok();
    Console_Print(MSG_LOG, "PACK lot %04u saved: %u packages, %lu pcs", static_cast<unsigned>(lot.lot),
                  static_cast<unsigned>(lot.stats.packages), static_cast<unsigned long>(lot.stats.pieces));
    return true;
}

bool packing_busy(void)
{
    return lot_pending || counter.state() != PackState::IDLE;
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
        buzzer_ok();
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

uint32_t packing_revision(void)
{
    return revision;
}

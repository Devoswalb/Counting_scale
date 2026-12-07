#include "bulk_mode.h"

#include "config/machine_config.h"
#include "drivers/buzzer/buzzer.h"
#include "modules/console/console.h"
#include "modules/packing/packing.h"
#include "modules/persistence/persistence.h"
#include "modules/sampling/sampling.h"
#include "modules/scale/scale.h"

using weigh::BulkEvent;
using weigh::BulkState;
using weigh::SampleCheck;

namespace
{
weigh::BulkCounter counter;
uint32_t revision = 0;
uint16_t entry = 30;

const uint16_t ENTRY_MAX = 1000;

void log_estimate(const char *what)
{
    const weigh::BulkEstimate &e = counter.estimate();
    Console_Print(MSG_LOG, "BULK %s: %.2f g -> %ld +-%ld pcs (P=%.1f%%, sample %u)", what,
                  static_cast<double>(e.net_g), static_cast<long>(e.k_hat), static_cast<long>(e.margin),
                  e.p_k_hat * 100.0, static_cast<unsigned>(counter.sample_pieces()));
}

void on_stable(float grams)
{
    switch (counter.on_stable(grams))
    {
    case BulkEvent::NONE:
        return;
    case BulkEvent::ENLARGED:
        buzzer_play(2200, 40, 1);
        log_estimate("sample enlarged");
        break;
    case BulkEvent::TARGET_REACHED:
        buzzer_play(2800, 60, 2);
        log_estimate("TARGET reached");
        break;
    case BulkEvent::EMPTY:
        Console_Print(MSG_LOG, "BULK tray empty");
        break;
    default:
        if (counter.estimate().valid)
            log_estimate("estimate");
        else
            Console_Print(MSG_LOG, "BULK %.1f g: over the scale capacity", static_cast<double>(grams));
        break;
    }
    revision++;
}

bool sampling_in_progress(void)
{
    const weigh::SessionState st = sampling_session().state();
    return st == weigh::SessionState::WAIT_ZERO || st == weigh::SessionState::ACTIVE ||
           st == weigh::SessionState::PENDING;
}
} // namespace

void bulk_init(void)
{
    entry = machine_config_get()->bulk.sample_pieces;
    bulk_apply_config();
    scale_add_stable_listener(on_stable);
}

void bulk_apply_config(void)
{
    const BulkConfig &cfg = machine_config_get()->bulk;
    weigh::BulkConfig c = counter.config();
    c.cv = cfg.cv_permil / 1000.0;
    c.sd_scale_g = cfg.noise_mg / 1000.0;
    c.target = static_cast<int32_t>(cfg.target);
    c.capacity_g = SCALE_CAPACITY_G;
    counter.set_config(c);
    revision++;
}

bool bulk_start(void)
{
    if (sampling_in_progress())
        return false;
    packing_stop();
    counter.start();
    revision++;
    Console_Print(MSG_LOG, "BULK started: empty tray, then tare (SET BULK 0 TARE 1)");
    return true;
}

void bulk_stop(void)
{
    if (counter.state() == BulkState::IDLE)
        return;
    counter.stop();
    revision++;
    Console_Print(MSG_LOG, "BULK stopped");
}

bool bulk_tare(void)
{
    if (counter.state() != BulkState::WAIT_ZERO)
        return false;
    scale_tare();
    counter.tared();
    buzzer_play(2000, 30, 2);
    revision++;
    Console_Print(MSG_LOG, "BULK tared: put %u pieces counted by hand (SET BULK 0 PIECES <n>)",
                  static_cast<unsigned>(entry));
    return true;
}

void bulk_entry_step(int32_t delta)
{
    int32_t v = static_cast<int32_t>(entry) + delta;
    if (v < 1)
        v = 1;
    if (v > ENTRY_MAX)
        v = ENTRY_MAX;
    entry = static_cast<uint16_t>(v);
    revision++;
}

uint16_t bulk_entry(void)
{
    return entry;
}

void bulk_set_entry(uint16_t n)
{
    entry = n < 1 ? 1 : (n > ENTRY_MAX ? ENTRY_MAX : n);
    revision++;
}

BulkTake bulk_take_sample(uint16_t n)
{
    if (counter.state() != BulkState::WAIT_SAMPLE)
        return BulkTake::NOT_WAITING;
    if (!scale_is_stable())
        return BulkTake::NOT_STABLE;
    const SampleCheck r = counter.set_sample(n, scale_stable_g());
    revision++;
    switch (r)
    {
    case SampleCheck::OK:
        buzzer_play(2500, 80, 2);
        Console_Print(MSG_LOG, "BULK sample: %u pcs, %.4f g each (+-%.2f%%). Add up to %ld pcs to refine it",
                      static_cast<unsigned>(n), counter.piece_g(), counter.piece_rel_error() * 196.0,
                      static_cast<long>(counter.enlarge_limit()));
        return BulkTake::OK;
    case SampleCheck::BAD_COUNT:
        buzzer_play(400, 300, 1);
        return BulkTake::BAD_COUNT;
    case SampleCheck::TOO_LIGHT:
        buzzer_play(400, 300, 1);
        return BulkTake::TOO_LIGHT;
    default:
        return BulkTake::NOT_WAITING;
    }
}

const weigh::BulkCounter &bulk_counter(void)
{
    return counter;
}

bool bulk_screen_wanted(void)
{
    return counter.state() != BulkState::IDLE;
}

uint32_t bulk_revision(void)
{
    return revision;
}

#include "sampling.h"

#include "config/machine_config.h"
#include "drivers/buzzer/buzzer.h"
#include "modules/console/console.h"
#include "modules/bulk/bulk_mode.h"
#include "modules/field_log/field_log.h"
#include "modules/packing/packing.h"
#include "modules/persistence/persistence.h"
#include "modules/scale/scale.h"

using weigh::Decision;
using weigh::FinishResult;
using weigh::SampleEvent;
using weigh::SessionState;

namespace
{
weigh::SamplingSession session;
bool acknowledged = true; // el resultado del último muestreo ya se vio
uint32_t revision = 0;
uint16_t pending_settle_ms = 0; // estabilización de la lectura que provocó la pregunta

void log_metrics(const char *what)
{
    const weigh::SessionMetrics &m = session.metrics();
    if (m.summary.m < 2)
        return;
    Console_Print(MSG_LOG, "SAMPLE %s: n=%u mean=%.3f g sd=%.3f g CV=%.2f%% obj %ld: %.1f%% max %ld", what,
                  static_cast<unsigned>(m.summary.m), m.summary.mean_g, m.summary.sd_g, m.summary.cv * 100.0,
                  static_cast<long>(session.config().target), m.certainty * 100.0, static_cast<long>(m.max_viable));
}

void on_stable(float grams)
{
    const SampleEvent ev = session.on_stable(grams);
    field_log_event(ev, ev == SampleEvent::PIECE_ACCEPTED ? session.last_piece_g() : session.last_delta());
    switch (ev)
    {
    case SampleEvent::PIECE_ACCEPTED:
        buzzer_play(2500, 40, 1);
        Console_Print(MSG_LOG, "SAMPLE piece %u: %.2f g", static_cast<unsigned>(session.pieces()),
                      static_cast<double>(session.last_piece_g()));
        break;
    case SampleEvent::SUSPECT_DOUBLE:
    case SampleEvent::SUSPECT_RANGE:
        pending_settle_ms = scale_last_settle_ms();
        buzzer_play(800, 120, 2);
        Console_Print(MSG_LOG, "SAMPLE %s %.2f g: SET SAMPLE 0 ACCEPT 1 (count) | 0 (discard)",
                      ev == SampleEvent::SUSPECT_DOUBLE ? "double?" : "out of range",
                      static_cast<double>(session.pending_weight()));
        revision++;
        break;
    case SampleEvent::FIRST_INCONSISTENT:
        buzzer_play(400, 400, 1);
        Console_Print(MSG_ERR, "SAMPLE: first pieces inconsistent, restart with START SAMPLE 0");
        revision++;
        break;
    case SampleEvent::PIECE_REMOVED:
        buzzer_play(1500, 40, 2);
        Console_Print(MSG_LOG, "SAMPLE last piece removed (%u left)", static_cast<unsigned>(session.pieces()));
        break;
    case SampleEvent::REMOVAL_UNMATCHED:
        buzzer_play(800, 120, 1);
        Console_Print(MSG_LOG, "SAMPLE weight removed does not match the last piece: sample unchanged");
        break;
    case SampleEvent::TRAY_OFF:
        Console_Print(MSG_LOG, "SAMPLE tray off");
        break;
    case SampleEvent::TRAY_EMPTIED:
        buzzer_play(2000, 30, 2);
        Console_Print(MSG_LOG, "SAMPLE tray emptied, counting continues");
        break;
    default:
        break;
    }
}
} // namespace

void sampling_init(void)
{
    sampling_apply_config();
    scale_add_stable_listener(on_stable);
}

void sampling_apply_config(void)
{
    const SampleConfig &cfg = machine_config_get()->sample;
    weigh::Risks risks;
    risks.short_max = cfg.risk_short_ppm / 1e6;
    risks.over_max = cfg.risk_over_ppm / 1e6;
    weigh::ModelConfig model = session.config().model;
    model.sd_bag_g = cfg.bag_sd_cg / 100.0;
    weigh::SamplerConfig sampler = session.config().sampler;
    sampler.single_lo = cfg.piece_lo_pct / 100.0f;
    sampler.single_hi = cfg.piece_hi_pct / 100.0f;
    sampler.double_hi = cfg.double_hi_pct / 100.0f;
    session.set_sampler_config(sampler);
    session.set_risks(risks);
    session.set_model_config(model);
    session.set_target(cfg.target);
}

// Si había un muestreo sin terminar, su fila de sesión queda como abandonada.
static void close_log(bool abandoned)
{
    if (field_log_session_open())
        field_log_session_end(session, abandoned);
}

bool sampling_start(void)
{
    packing_stop(); // el conteo usa el muestreo anterior: se para
    bulk_stop();    // la balanza es del muestreo
    close_log(true);
    session.start(scale_is_stable(), scale_stable_g());
    field_log_session_begin();
    acknowledged = false;
    revision++;
    Console_Print(MSG_LOG, "SAMPLE started: place the pieces one by one (min %u)",
                  static_cast<unsigned>(session.config().min_pieces));
    return true;
}

FinishResult sampling_finish(void)
{
    const FinishResult r = session.finish();
    revision++;
    if (r == FinishResult::OK)
    {
        close_log(false);
        buzzer_play(2500, 80, 3);
        log_metrics("done");
    }
    return r;
}

void sampling_cancel(void)
{
    packing_stop();
    close_log(true);
    session.cancel();
    acknowledged = true;
    revision++;
}

bool sampling_decide(bool accept)
{
    const SampleEvent kind = session.pending_kind();
    const float weight = session.pending_weight();
    const Decision d = accept ? Decision::ACCEPT : Decision::DISCARD;
    if (!session.resolve(d))
        return false;
    field_log_resolved(kind, d, weight, pending_settle_ms);
    Console_Print(MSG_LOG, "SAMPLE %s (%u pieces)", accept ? "counted" : "discarded",
                  static_cast<unsigned>(session.pieces()));
    revision++;
    return true;
}

const weigh::SamplingSession &sampling_session(void)
{
    return session;
}

bool sampling_screen_wanted(void)
{
    const SessionState st = session.state();
    return st == SessionState::WAIT_ZERO || st == SessionState::ACTIVE || st == SessionState::PENDING ||
           (st == SessionState::DONE && !acknowledged);
}

void sampling_acknowledge(void)
{
    acknowledged = true;
}

uint32_t sampling_revision(void)
{
    return revision;
}

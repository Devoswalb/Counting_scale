#include "domain_sample.h"

#include "config/machine_config.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"
#include "modules/sampling/sampling.h"

using weigh::FinishResult;
using weigh::SessionState;

static const char *const STATE_NAMES[] = {"IDLE", "WAIT_ZERO", "ACTIVE", "PENDING", "DONE"};

static void print_sample(void)
{
    const weigh::SamplingSession &s = sampling_session();
    const weigh::SessionMetrics &m = s.metrics();
    const SampleConfig &cfg = machine_config_get()->sample;
    Console_Print(MSG_OUT, "SAMPLE 0 %s COUNT=%u TARGET=%u RSHORT=%lu ROVER=%lu BAGSD=%u",
                  STATE_NAMES[static_cast<int>(s.state())], static_cast<unsigned>(s.pieces()),
                  static_cast<unsigned>(cfg.target), static_cast<unsigned long>(cfg.risk_short_ppm),
                  static_cast<unsigned long>(cfg.risk_over_ppm), static_cast<unsigned>(cfg.bag_sd_cg));
    Console_Print(MSG_OUT, "  LOW=%u%% HIGH=%u%% DOUBLE=%u%% of the median", static_cast<unsigned>(cfg.piece_lo_pct),
                  static_cast<unsigned>(cfg.piece_hi_pct), static_cast<unsigned>(cfg.double_hi_pct));
    if (m.summary.m >= 2)
        Console_Print(MSG_OUT, "  mean=%.3f g sd=%.3f g sd_sup=%.3f g CV=%.2f%% certainty=%.2f%% max=%ld%s%s",
                      m.summary.mean_g, m.summary.sd_g, m.summary.sd_sup_g, m.summary.cv * 100.0,
                      m.certainty * 100.0, static_cast<long>(m.max_viable),
                      m.over_capacity ? " OVER_CAPACITY" : "", m.light_pieces ? " LIGHT_PIECES" : "");
    if (s.pieces_missing() > 0 && (s.state() == SessionState::ACTIVE || s.state() == SessionState::PENDING))
        Console_Print(MSG_OUT, "  %u more pieces needed to finish", static_cast<unsigned>(s.pieces_missing()));
}

// Cambia un valor de la configuración y lo aplica a la sesión (SAVE lo guarda).
static void apply(void)
{
    machine_config_mark_dirty();
    sampling_apply_config();
    print_sample();
}

// Márgenes de las preguntas: LOW < 100 < HIGH < DOUBLE (en % de la mediana).
static void set_margin(ParamType param, int32_t value)
{
    const SampleConfig &now = machine_config_get()->sample;
    uint16_t lo = now.piece_lo_pct, hi = now.piece_hi_pct, dbl = now.double_hi_pct;
    if (param == PARAM_LOW)
        lo = static_cast<uint16_t>(value);
    else if (param == PARAM_HIGH)
        hi = static_cast<uint16_t>(value);
    else
        dbl = static_cast<uint16_t>(value);
    if (!(lo < 100 && hi > 100 && dbl > hi))
    {
        Console_Print(MSG_ERR, "SAMPLE: needs LOW < 100 < HIGH < DOUBLE (now %u / %u / %u)", static_cast<unsigned>(lo),
                      static_cast<unsigned>(hi), static_cast<unsigned>(dbl));
        return;
    }
    SampleConfig &cfg = machine_config_edit()->sample;
    cfg.piece_lo_pct = lo;
    cfg.piece_hi_pct = hi;
    cfg.double_hi_pct = dbl;
    apply();
}

static void handle_set(const Event &evt)
{
    SampleConfig &cfg = machine_config_edit()->sample;
    switch (evt.param)
    {
    case PARAM_ACCEPT:
        if (!sampling_decide(evt.value == 1))
            Console_Print(MSG_ERR, "SAMPLE: no question pending");
        break;
    case PARAM_TARGET:
        cfg.target = static_cast<uint16_t>(evt.value);
        apply();
        break;
    case PARAM_RSHORT:
        cfg.risk_short_ppm = static_cast<uint32_t>(evt.value);
        apply();
        break;
    case PARAM_ROVER:
        cfg.risk_over_ppm = static_cast<uint32_t>(evt.value);
        apply();
        break;
    case PARAM_BAGSD:
        cfg.bag_sd_cg = static_cast<uint16_t>(evt.value);
        apply();
        break;
    case PARAM_LOW:
    case PARAM_HIGH:
    case PARAM_DOUBLE:
        set_margin(evt.param, evt.value);
        break;
    case PARAM_STATE:
    case PARAM_COUNTER:
        Console_Print(MSG_ERR, "SAMPLE: STATE and COUNT are read-only");
        break;
    default:
        Console_Print(MSG_ERR, "Usage: SET SAMPLE 0 ACCEPT 1|0 | TARGET <n> | RSHORT <ppm> | ROVER <ppm> | BAGSD <cg>"
                               " | LOW / HIGH / DOUBLE <%%>");
        break;
    }
}

static void handle_stop(const Event &evt)
{
    const weigh::SamplingSession &s = sampling_session();
    const FinishResult r = sampling_finish();
    // Desde el menú, el motivo se ve en la pantalla de muestreo; por consola, error.
    const bool from_ui = evt.source == EVT_SRC_UI;
    switch (r)
    {
    case FinishResult::OK:
        print_sample();
        break;
    case FinishResult::TOO_FEW:
        if (!from_ui)
            Console_Print(MSG_ERR, "SAMPLE: %u more pieces needed (min %u)", static_cast<unsigned>(s.pieces_missing()),
                          static_cast<unsigned>(s.config().min_pieces));
        break;
    case FinishResult::PENDING:
        if (!from_ui)
            Console_Print(MSG_ERR, "SAMPLE: answer the question first (SET SAMPLE 0 ACCEPT 1|0)");
        break;
    case FinishResult::NOT_ACTIVE:
        Console_Print(MSG_ERR, "SAMPLE: no sampling in progress");
        break;
    }
}

void machine_sample_handle(const Event &evt)
{
    if (evt.id != 0)
        return;
    switch (evt.type)
    {
    case EVT_GET:
        print_sample();
        break;
    case EVT_SET:
        handle_set(evt);
        break;
    case EVT_START:
        sampling_start();
        break;
    case EVT_STOP:
        handle_stop(evt);
        break;
    case EVT_SAVE:
        machine_config_mark_dirty();
        machine_config_save();
        break;
    default:
        Console_Print(MSG_ERR, "SAMPLE: command not supported");
        break;
    }
}

static bool sample_get(uint8_t id, ParamType param, int32_t *out)
{
    if (id != 0)
        return false;
    const SampleConfig &cfg = machine_config_get()->sample;
    switch (param)
    {
    case PARAM_STATE:
        *out = static_cast<int32_t>(sampling_session().state());
        return true;
    case PARAM_COUNTER:
        *out = sampling_session().pieces();
        return true;
    case PARAM_TARGET:
        *out = cfg.target;
        return true;
    case PARAM_RSHORT:
        *out = static_cast<int32_t>(cfg.risk_short_ppm);
        return true;
    case PARAM_ROVER:
        *out = static_cast<int32_t>(cfg.risk_over_ppm);
        return true;
    case PARAM_BAGSD:
        *out = cfg.bag_sd_cg;
        return true;
    case PARAM_LOW:
        *out = cfg.piece_lo_pct;
        return true;
    case PARAM_HIGH:
        *out = cfg.piece_hi_pct;
        return true;
    case PARAM_DOUBLE:
        *out = cfg.double_hi_pct;
        return true;
    default:
        return false;
    }
}

static const DomainOps SAMPLE_OPS = {machine_sample_handle, sample_get, nullptr};

const DomainOps *domain_sample_ops(void)
{
    return &SAMPLE_OPS;
}

void domain_sample_init(void)
{
    sampling_init();
}

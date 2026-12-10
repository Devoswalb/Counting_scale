#include "domain_scale.h"

#include <math.h>
#include <stdio.h>

#include "config/machine_config.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"
#include "modules/scale/scale.h"

static const char *source_name(void)
{
    switch (scale_source())
    {
    case SCALE_HX711:
        return "HX711";
    case SCALE_SIM:
        return "SIM";
    default:
        return "DETECTING";
    }
}

static void print_scale(void)
{
    const ScaleError err = scale_error();
    const char *err_name = err == SCALE_ERR_NO_DATA     ? " NO_DATA"
                           : err == SCALE_ERR_SATURATED ? " SATURATED"
                           : err == SCALE_ERR_WIRING    ? " WIRING"
                                                        : "";
    Console_Print(MSG_OUT, "SCALE 0 %.2f g %s %s%s%s", static_cast<double>(scale_net_g()),
                  scale_is_stable() ? "STABLE" : "UNSTABLE", source_name(), err_name,
                  scale_is_calibrated() ? "" : " UNCALIBRATED");
    // Sin lecturas válidas (sin datos o cableado roto), el último RAW no dice nada.
    char raw[16];
    if (err == SCALE_ERR_NO_DATA || err == SCALE_ERR_WIRING)
        snprintf(raw, sizeof(raw), "----");
    else
        snprintf(raw, sizeof(raw), "%ld", static_cast<long>(scale_raw()));
    Console_Print(MSG_OUT, "  RAW=%s FACTOR=%ld counts/kg RATE=%.0f/s CAL_ID=%u", raw,
                  static_cast<long>(lroundf(scale_calibration().counts_per_g * 1000.0f)),
                  static_cast<double>(scale_rate()), static_cast<unsigned>(machine_config_get()->scale.cal_id));
}

// Copia la calibración en la configuración (SAVE SCALE 0 la guarda).
static void store_calibration(void)
{
    ScaleConfig &cfg = machine_config_edit()->scale;
    cfg.counts_per_g = scale_calibration().counts_per_g;
    cfg.zero_counts = scale_calibration().zero_counts;
    cfg.calibrated = scale_is_calibrated() ? 1 : 0;
    cfg.cal_id++;
    machine_config_mark_dirty();
}

static void calibrate(int32_t grams)
{
    switch (scale_calibrate(static_cast<float>(grams)))
    {
    case SCALE_CAL_OK:
        machine_config_edit()->scale.cal_mass_g = static_cast<uint16_t>(grams);
        store_calibration();
        Console_Print(MSG_OUT, "SCALE 0 calibrated with %ld g: FACTOR=%ld counts/kg (SAVE SCALE 0 to keep it)",
                      static_cast<long>(grams), static_cast<long>(lroundf(scale_calibration().counts_per_g * 1000.0f)));
        break;
    case SCALE_CAL_NOT_STABLE:
        Console_Print(MSG_ERR, "SCALE: wait for a stable reading");
        break;
    case SCALE_CAL_MASS_RANGE:
        Console_Print(MSG_ERR, "SCALE: calibration mass must be 50..2000 g");
        break;
    case SCALE_CAL_TOO_LITTLE:
        Console_Print(MSG_ERR, "SCALE: reading barely changed: TARE empty, then put the mass and CAL");
        break;
    case SCALE_CAL_FACTOR_RANGE:
        Console_Print(MSG_ERR, "SCALE: resulting factor out of range: check the load cell");
        break;
    case SCALE_CAL_NO_SCALE:
        Console_Print(MSG_ERR, "SCALE: no readings (HX711 not ready or failing)");
        break;
    }
}

static void handle_set(const Event &evt)
{
    switch (evt.param)
    {
    case PARAM_TARE:
        if (evt.value != 1)
        {
            Console_Print(MSG_ERR, "Usage: SET SCALE 0 TARE 1");
            return;
        }
        scale_tare();
        Console_Print(MSG_OUT, "SCALE 0 tared");
        break;
    case PARAM_CAL:
        calibrate(evt.value);
        break;
    case PARAM_FACTOR:
        if (evt.value == 0)
        {
            Console_Print(MSG_ERR, "SCALE: FACTOR cannot be 0");
            return;
        }
        scale_set_counts_per_g(static_cast<float>(evt.value) / 1000.0f);
        store_calibration();
        print_scale();
        break;
    case PARAM_ADD:
        if (!scale_sim_add_mg(evt.value))
        {
            Console_Print(MSG_ERR, "SCALE: ADD only works with the simulator");
            return;
        }
        Console_Print(MSG_OUT, "SCALE 0 SIM load %.3f g", scale_sim_load_mg() / 1000.0);
        break;
    case PARAM_VALUE:
    case PARAM_STATE:
    case PARAM_RAW:
        Console_Print(MSG_ERR, "SCALE: VALUE, STATE and RAW are read-only");
        break;
    default:
        Console_Print(MSG_ERR, "Usage: SET SCALE 0 TARE 1 | CAL <g> | FACTOR <counts/kg> | ADD <mg>");
        break;
    }
}

void machine_scale_handle(const Event &evt)
{
    if (evt.id != 0)
        return;
    switch (evt.type)
    {
    case EVT_GET:
        print_scale();
        break;
    case EVT_SET:
        handle_set(evt);
        break;
    case EVT_SAVE:
        machine_config_mark_dirty();
        machine_config_save();
        break;
    default:
        Console_Print(MSG_ERR, "SCALE: command not supported");
        break;
    }
}

static bool scale_get(uint8_t id, ParamType param, int32_t *out)
{
    if (id != 0)
        return false;
    switch (param)
    {
    case PARAM_VALUE:
        *out = static_cast<int32_t>(lroundf(scale_net_g() * 1000.0f));
        return true;
    case PARAM_STATE:
        *out = scale_is_stable() ? 1 : 0;
        return true;
    case PARAM_RAW:
        *out = scale_raw();
        return true;
    case PARAM_CAL:
        *out = machine_config_get()->scale.cal_mass_g;
        return true;
    case PARAM_FACTOR:
        *out = static_cast<int32_t>(lroundf(scale_calibration().counts_per_g * 1000.0f));
        return true;
    default:
        return false;
    }
}

static const DomainOps SCALE_OPS = {machine_scale_handle, scale_get, nullptr};

const DomainOps *domain_scale_ops(void)
{
    return &SCALE_OPS;
}

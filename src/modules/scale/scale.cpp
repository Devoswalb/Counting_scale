#include "scale.h"

#include <Arduino.h>
#include <math.h>

#include "config/pins.h"
#include "drivers/hx711/hx711.h"
#include "lib/weigh_core/stability.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"
#include "scale_sim.h"

namespace
{
constexpr uint32_t DETECT_MS = 1500;     // tiempo para que el HX711 dé su primera conversión
constexpr uint32_t RATE_MS = 2000;       // tiempo de medida del ritmo
constexpr uint32_t NO_DATA_MS = 1000;    // sin conversiones: fallo
constexpr uint8_t BAD_READS_FAULT = 3;   // lecturas rechazadas seguidas: fallo de cableado
constexpr uint32_t BAD_RETRY_MS = 100;   // con el cableado roto, reintentar cada 100 ms
constexpr float POWER_ON_ZERO_BAND_G = 200.0f;
constexpr float SIM_COUNTS_PER_G = 1000.0f; // el simulador imita un HX711
constexpr int32_t SIM_ZERO_COUNTS = 50000;   // bandeja vacía ≠ 0 cuentas, como en la realidad

weigh::StabilityDetector detector;
weigh::ScaleCalibration cal;
bool calibrated = false;
constexpr int MAX_LISTENERS = 3;
ScaleStableListener listeners[MAX_LISTENERS] = {};

ScaleSource source = SCALE_DETECTING;
ScaleError error = SCALE_ERR_NONE;
uint32_t init_ms = 0;
uint32_t last_sample_ms = 0;

// Medida del ritmo de conversión.
uint32_t rate_start_ms = 0;
uint16_t rate_samples = 0;
float rate = 0.0f;

bool zero_pending = true; // cero al encender, con la primera meseta
bool was_stable = false;
uint32_t moving_since_ms = 0;
uint16_t settle_ms = 0;
int32_t last_raw = 0;
uint8_t bad_reads = 0;          // lecturas rechazadas seguidas (cableado)
uint32_t bad_retry_ms = 0;      // no leer antes de este instante
float tare_g = 0.0f;
float last_net_g = 0.0f;

void set_error(ScaleError e)
{
    if (e == error)
        return;
    error = e;
    detector.reset();
    if (e == SCALE_ERR_NO_DATA)
        Console_Print(MSG_ERR, "SCALE: HX711 not responding");
    else if (e == SCALE_ERR_SATURATED)
        Console_Print(MSG_ERR, "SCALE: HX711 saturated (overload or load cell wiring)");
    else if (e == SCALE_ERR_WIRING)
        Console_Print(MSG_ERR, "SCALE: HX711 wiring fault: DOUT stays low after a read (DOUT shorted to SCK or GND?)");
    else
        Console_Print(MSG_LOG, "SCALE: readings back");
}

bool read_sample(uint32_t now, int32_t *raw)
{
    if (source == SCALE_SIM)
    {
        float g = 0.0f;
        if (!scale_sim_poll(now, &g))
            return false;
        *raw = static_cast<int32_t>(lroundf(g * SIM_COUNTS_PER_G)) + SIM_ZERO_COUNTS;
        return true;
    }
    if (static_cast<int32_t>(now - bad_retry_ms) < 0)
        return false;
    switch (hx711_read(raw))
    {
    case Hx711Read::OK:
        bad_reads = 0;
        return true;
    case Hx711Read::BAD_WIRING:
        // La línea "responde" (no es falta de datos), pero el valor no vale.
        last_sample_ms = now;
        bad_retry_ms = now + BAD_RETRY_MS;
        if (bad_reads < BAD_READS_FAULT)
            bad_reads++;
        if (bad_reads >= BAD_READS_FAULT)
            set_error(SCALE_ERR_WIRING);
        return false;
    default:
        return false;
    }
}

void detect(uint32_t now)
{
    if (hx711_ready())
    {
        source = SCALE_HX711;
        Console_Print(MSG_LOG, "SCALE: HX711 found");
    }
    else if (now - init_ms >= DETECT_MS)
    {
        source = SCALE_SIM;
        scale_sim_reset();
        rate = 80.0f; // el simulador da una muestra cada 12 ms
        detector = weigh::StabilityDetector(weigh::stability_for_rate(rate));
        Console_Print(MSG_ERR, "SCALE: HX711 not found, using the simulator (SET SCALE 0 ADD <mg>)");
    }
    last_sample_ms = rate_start_ms = now;
}

void measure_rate(uint32_t now)
{
    if (rate > 0.0f)
        return;
    rate_samples++;
    if (now - rate_start_ms < RATE_MS)
        return;
    rate = rate_samples * 1000.0f / static_cast<float>(now - rate_start_ms);
    detector = weigh::StabilityDetector(weigh::stability_for_rate(rate));
    Console_Print(MSG_LOG, "SCALE: %.0f readings/s%s", static_cast<double>(rate),
                  rate < 40.0f ? " (RATE pin to VCC gives 80/s: faster sampling)" : "");
}

void power_on_zero(float abs_g)
{
    zero_pending = false;
    if (weigh::cal_power_on_zero_ok(calibrated, abs_g, POWER_ON_ZERO_BAND_G))
    {
        tare_g = abs_g;
        last_net_g -= abs_g;
        detector.reset();
        Console_Print(MSG_LOG, "SCALE: zeroed at power on");
    }
    else
    {
        Console_Print(MSG_ERR, "SCALE: %.0f g on the tray at power on: not zeroed (TARE or calibrate)",
                      static_cast<double>(abs_g));
    }
}
} // namespace

void scale_init(void)
{
    const ScaleConfig &cfg = machine_config_get()->scale;
    cal.counts_per_g = cfg.counts_per_g != 0.0f ? cfg.counts_per_g : 1000.0f;
    cal.zero_counts = cfg.zero_counts;
    calibrated = cfg.calibrated != 0;

    hx711_begin(PIN_HX711_DOUT, PIN_HX711_SCK);
    source = SCALE_DETECTING;
    error = SCALE_ERR_NONE;
    init_ms = millis();
    rate = 0.0f;
    rate_samples = 0;
    bad_reads = 0;
    bad_retry_ms = 0;
    zero_pending = true;
    tare_g = last_net_g = 0.0f;
    detector.reset();
}

void scale_update(void)
{
    const uint32_t now = millis();
    if (source == SCALE_DETECTING)
    {
        detect(now);
        if (source == SCALE_DETECTING)
            return;
    }

    int32_t raw = 0;
    if (!read_sample(now, &raw))
    {
        if (source == SCALE_HX711 && now - last_sample_ms >= NO_DATA_MS)
            set_error(SCALE_ERR_NO_DATA);
        return;
    }
    last_sample_ms = now;
    last_raw = raw;
    measure_rate(now);

    if (hx711_saturated(raw))
    {
        set_error(SCALE_ERR_SATURATED);
        return;
    }
    set_error(SCALE_ERR_NONE);

    const float abs_g = weigh::cal_grams(cal, raw);
    last_net_g = abs_g - tare_g;
    if (rate <= 0.0f)
        return; // hasta conocer el ritmo no se sabe qué es una lectura estable
    const bool became = detector.add(now, last_net_g);
    if (was_stable && !detector.is_stable())
        moving_since_ms = now;
    was_stable = detector.is_stable();
    if (!became)
        return;
    const uint32_t settle = now - moving_since_ms;
    settle_ms = settle > 65535u ? 65535u : static_cast<uint16_t>(settle);
    if (zero_pending)
    {
        power_on_zero(detector.stable_value() + tare_g);
        return;
    }
    for (ScaleStableListener l : listeners)
        if (l)
            l(detector.stable_value());
}

void scale_tare(void)
{
    // Con la lectura estable se usa la media de la meseta; si no, la última.
    const float now_g = detector.is_stable() ? detector.stable_value() : last_net_g;
    tare_g += now_g;
    last_net_g -= now_g;
    zero_pending = false;
    detector.reset();
}

float scale_net_g(void)
{
    return last_net_g;
}

bool scale_is_stable(void)
{
    return error == SCALE_ERR_NONE && detector.is_stable();
}

float scale_stable_g(void)
{
    return detector.stable_value();
}

bool scale_is_simulated(void)
{
    return source == SCALE_SIM;
}

ScaleSource scale_source(void)
{
    return source;
}

ScaleError scale_error(void)
{
    return error;
}

int32_t scale_raw(void)
{
    return last_raw;
}

float scale_rate(void)
{
    return rate;
}

uint16_t scale_last_settle_ms(void)
{
    return settle_ms;
}

ScaleCalStatus scale_calibrate(float known_g)
{
    if (source == SCALE_DETECTING || error != SCALE_ERR_NONE)
        return SCALE_CAL_NO_SCALE;
    if (!detector.is_stable())
        return SCALE_CAL_NOT_STABLE;
    switch (weigh::cal_update(&cal, tare_g, detector.stable_value(), known_g, SCALE_CAPACITY_G))
    {
    case weigh::CalResult::OK:
        break;
    case weigh::CalResult::MASS_OUT_OF_RANGE:
        return SCALE_CAL_MASS_RANGE;
    case weigh::CalResult::TOO_LITTLE:
        return SCALE_CAL_TOO_LITTLE;
    default:
        return SCALE_CAL_FACTOR_RANGE;
    }
    calibrated = true;
    zero_pending = false;
    tare_g = 0.0f;
    last_net_g = weigh::cal_grams(cal, last_raw);
    detector.reset();
    return SCALE_CAL_OK;
}

void scale_set_counts_per_g(float counts_per_g)
{
    if (counts_per_g == 0.0f)
        return;
    // La tara está en gramos: se reescala para que siga en el mismo punto.
    tare_g = tare_g * cal.counts_per_g / counts_per_g;
    cal.counts_per_g = counts_per_g;
    calibrated = true;
    last_net_g = weigh::cal_grams(cal, last_raw) - tare_g;
    detector.reset();
}

const weigh::ScaleCalibration &scale_calibration(void)
{
    return cal;
}

bool scale_is_calibrated(void)
{
    return calibrated;
}

bool scale_add_stable_listener(ScaleStableListener l)
{
    for (ScaleStableListener &slot : listeners)
    {
        if (slot == l)
            return true;
        if (!slot)
        {
            slot = l;
            return true;
        }
    }
    return false;
}

bool scale_sim_add_mg(int32_t mg)
{
    if (source != SCALE_SIM)
        return false;
    scale_sim_set_load_mg(scale_sim_get_load_mg() + mg);
    return true;
}

int32_t scale_sim_load_mg(void)
{
    return scale_sim_get_load_mg();
}

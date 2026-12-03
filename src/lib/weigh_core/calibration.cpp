#include "calibration.h"

#include <math.h>

namespace weigh
{

CalResult cal_update(ScaleCalibration *cal, float tare_g, float net_g, float known_g, float capacity_g)
{
    if (!(known_g >= CAL_MIN_MASS_G && known_g <= capacity_g))
        return CalResult::MASS_OUT_OF_RANGE;
    // Con la masa, la lectura debe moverse al menos un 20 % de lo esperado.
    if (fabsf(net_g) < 0.2f * known_g)
        return CalResult::TOO_LITTLE;
    const float factor = cal->counts_per_g * net_g / known_g;
    const float mag = fabsf(factor);
    if (mag < CAL_MIN_FACTOR || mag > CAL_MAX_FACTOR)
        return CalResult::FACTOR_OUT_OF_RANGE;
    cal->zero_counts += tare_g * cal->counts_per_g; // la tara pasa a ser el cero
    cal->counts_per_g = factor;
    return CalResult::OK;
}

bool cal_power_on_zero_ok(bool calibrated, float abs_g, float band_g)
{
    return !calibrated || fabsf(abs_g) <= band_g;
}

StabilityConfig stability_for_rate(float samples_per_s)
{
    StabilityConfig c;
    if (samples_per_s >= 40.0f)
        return c; // 300 ms, 8 muestras
    const float rate = samples_per_s < 5.0f ? 5.0f : samples_per_s;
    c.min_samples = 5;
    const float period_ms = 1000.0f / rate;
    // La ventana abarca min_samples − 1 periodos (con un 10 % de margen por el
    // retraso con que el bucle recoge cada muestra): a 10/s, 360 ms y 5 muestras.
    const float window = (c.min_samples - 1) * period_ms * 0.9f;
    c.window_ms = static_cast<uint16_t>(window < 300.0f ? 300.0f : window);
    return c;
}

} // namespace weigh

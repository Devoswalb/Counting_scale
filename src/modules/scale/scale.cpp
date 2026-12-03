#include "scale.h"

#include <Arduino.h>

#include "lib/weigh_core/stability.h"
#include "scale_sim.h"

namespace
{
weigh::StabilityDetector detector;
ScaleStableListener listener = nullptr;
float offset_g = 0.0f; // tara
float last_raw_g = 0.0f;
float last_net_g = 0.0f;
} // namespace

void scale_init(void)
{
    scale_sim_reset();
    detector.reset();
    offset_g = last_raw_g = last_net_g = 0.0f;
}

void scale_update(void)
{
    float raw = 0.0f;
    const uint32_t now = millis();
    if (!scale_sim_poll(now, &raw))
        return;
    last_raw_g = raw;
    last_net_g = raw - offset_g;
    if (detector.add(now, last_net_g) && listener)
        listener(detector.stable_value());
}

void scale_tare(void)
{
    // Con la lectura estable se usa la media de la meseta; si no, la última.
    offset_g += detector.is_stable() ? detector.stable_value() : last_net_g;
    last_net_g = last_raw_g - offset_g;
    detector.reset();
}

float scale_net_g(void)
{
    return last_net_g;
}

bool scale_is_stable(void)
{
    return detector.is_stable();
}

float scale_stable_g(void)
{
    return detector.stable_value();
}

bool scale_is_simulated(void)
{
    return true;
}

void scale_set_stable_listener(ScaleStableListener l)
{
    listener = l;
}

bool scale_sim_add_mg(int32_t mg)
{
    scale_sim_set_load_mg(scale_sim_get_load_mg() + mg);
    return true;
}

int32_t scale_sim_load_mg(void)
{
    return scale_sim_get_load_mg();
}

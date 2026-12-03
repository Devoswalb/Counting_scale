#include "scale_sim.h"

#include <math.h>

namespace
{
const uint32_t PERIOD_MS = 12;      // ~80 muestras/s
const float NOISE_G = 0.03f;        // desviación del ruido
const float SETTLE_TAU_MS = 150.0f; // amortiguación de la oscilación
const float SETTLE_HZ = 5.0f;
const float SETTLE_GAIN = 0.3f;     // amplitud inicial: 30 % del cambio de peso

int32_t load_mg = 0;
float step_g = 0.0f;          // último cambio de peso
uint32_t step_ms = 0;         // cuándo ocurrió
bool step_pending = false;    // se fija el instante en la siguiente muestra
uint32_t last_ms = 0;
bool started = false;
uint32_t rng = 0x12345678u;

float uniform01()
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (rng + 0.5f) / 4294967296.0f;
}

float gaussian()
{
    return sqrtf(-2.0f * logf(uniform01())) * cosf(6.2831853f * uniform01());
}
} // namespace

void scale_sim_reset(void)
{
    load_mg = 0;
    step_g = 0.0f;
    step_pending = false;
    started = false;
}

void scale_sim_set_load_mg(int32_t mg)
{
    step_g = (mg - load_mg) / 1000.0f;
    step_pending = true;
    load_mg = mg;
}

int32_t scale_sim_get_load_mg(void)
{
    return load_mg;
}

bool scale_sim_poll(uint32_t now_ms, float *grams)
{
    if (started && now_ms - last_ms < PERIOD_MS)
        return false;
    started = true;
    last_ms = now_ms;
    if (step_pending)
    {
        step_ms = now_ms;
        step_pending = false;
    }

    float value = load_mg / 1000.0f + NOISE_G * gaussian();
    const float dt = static_cast<float>(now_ms - step_ms);
    if (step_g != 0.0f && dt < 10.0f * SETTLE_TAU_MS)
        value -= SETTLE_GAIN * step_g * expf(-dt / SETTLE_TAU_MS) * cosf(6.2831853f * SETTLE_HZ * dt / 1000.0f);
    *grams = value;
    return true;
}

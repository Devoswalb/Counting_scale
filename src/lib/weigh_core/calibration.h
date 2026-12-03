#pragma once

#include <stdint.h>

#include "stability.h"

// Calibración de la balanza y ajustes que dependen del ADC (sin hardware).
//
//   gramos = (cuentas − zero_counts) / counts_per_g
//
// Procedimiento: bandeja vacía → TARA; poner una masa conocida → CAL <gramos>.
// La calibración toma como nuevo cero el punto de la tara y ajusta el factor
// para que la lectura neta sea la masa conocida. Si la célula está conectada
// al revés, el factor sale negativo y el peso se lee bien igualmente.

namespace weigh
{

struct ScaleCalibration
{
    float counts_per_g = 1000.0f; // ≈ célula de 2 kg a 1 mV/V con el HX711 a 3,3 V
    float zero_counts = 0.0f;     // cuentas con la bandeja vacía
};

enum class CalResult : uint8_t
{
    OK,
    MASS_OUT_OF_RANGE, // masa conocida fuera de [CAL_MIN_MASS_G, capacidad]
    TOO_LITTLE,        // la lectura apenas cambió: ¿hay masa en la bandeja?
    FACTOR_OUT_OF_RANGE
};

constexpr float CAL_MIN_MASS_G = 50.0f;
constexpr float CAL_MIN_FACTOR = 50.0f;     // |cuentas por gramo| admitidas
constexpr float CAL_MAX_FACTOR = 50000.0f;

inline float cal_grams(const ScaleCalibration &cal, int32_t counts)
{
    return (static_cast<float>(counts) - cal.zero_counts) / cal.counts_per_g;
}

// Nueva calibración a partir de la lectura estable con la masa conocida.
// `tare_g`: tara vigente (lectura absoluta de la bandeja vacía); `net_g`:
// lectura neta estable con la masa. Solo cambia `cal` si devuelve OK.
CalResult cal_update(ScaleCalibration *cal, float tare_g, float net_g, float known_g, float capacity_g);

// Cero al encender: se acepta si la lectura queda a menos de `band_g` del cero
// calibrado (sin calibrar se acepta siempre).
bool cal_power_on_zero_ok(bool calibrated, float abs_g, float band_g);

// Detección de lecturas estables según el ritmo del ADC: con 80/s, 8 muestras
// en 300 ms; con 10/s, 5 muestras (≈ 400 ms).
StabilityConfig stability_for_rate(float samples_per_s);

} // namespace weigh

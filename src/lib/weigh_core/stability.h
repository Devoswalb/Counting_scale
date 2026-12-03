#pragma once

#include <stdint.h>

// Detector de lectura estable de la balanza (núcleo de cálculo, sin hardware).
//
// Recibe muestras (tiempo en ms, gramos) a cualquier ritmo; el HX711 da unas
// 80 por segundo. La lectura es estable cuando, dentro de una ventana de
// `window_ms`, todas las muestras caben en una banda de `band_g` gramos
// (máx − mín ≤ band_g) y hay al menos `min_samples`. El valor estable es la
// media de la ventana.
//
// Avisa una sola vez por meseta: al pasar de inestable a estable. Mientras la
// lectura sigue estable no vuelve a avisar, aunque la media cambie dentro de la
// banda.

namespace weigh
{

struct StabilityConfig
{
    uint16_t window_ms = 300;  // duración mínima de la meseta
    float band_g = 0.3f;       // máx − mín admitido dentro de la ventana
    uint8_t min_samples = 8;   // muestras mínimas en la ventana
};

class StabilityDetector
{
public:
    static const uint8_t CAPACITY = 64; // muestras guardadas (≈ 800 ms a 80/s)

    explicit StabilityDetector(const StabilityConfig &config = StabilityConfig());

    // Añade una muestra. Devuelve true si con ella la lectura acaba de volverse
    // estable; el valor queda en stable_value().
    bool add(uint32_t t_ms, float grams);

    bool is_stable() const { return stable_; }
    float stable_value() const { return stable_value_; }
    uint32_t stable_since_ms() const { return stable_since_; }

    void reset();
    const StabilityConfig &config() const { return config_; }

private:
    StabilityConfig config_;
    uint32_t t_[CAPACITY];
    float g_[CAPACITY];
    uint8_t head_ = 0;  // índice de la muestra más antigua
    uint8_t count_ = 0;
    bool stable_ = false;
    float stable_value_ = 0.0f;
    uint32_t stable_since_ = 0;

    bool window_stable(uint32_t now, float *mean) const;
};

} // namespace weigh

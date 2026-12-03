#pragma once

#include <stdint.h>

// Estadística del muestreo: pesos individuales de las piezas, media,
// desviación típica, CV y cota superior conservadora de σ.

namespace weigh
{

// Función de distribución normal estándar y su inversa (aproximación de
// Acklam, error relativo < 1,2e-9).
double normal_cdf(double z);
double normal_quantile(double p);

// Cota superior de σ con la confianza `confidence` (por ejemplo 0,95), a partir
// de la desviación de una muestra de m piezas:
//   σ_sup = σ̂ · √((m − 1) / χ²_{1−confidence, m−1})
// El cuantil de la chi-cuadrado se aproxima con Wilson-Hilferty (error < 1 %
// para m ≥ 10). Con m < 2 devuelve 0.
double sigma_upper(double sd, uint16_t m, double confidence);

struct SampleSummary
{
    uint16_t m = 0;       // piezas aceptadas
    double mean_g = 0.0;  // μ̂
    double sd_g = 0.0;    // σ̂ (con m − 1)
    double cv = 0.0;      // σ̂ / μ̂
    double sd_sup_g = 0.0; // σ_sup
    double min_g = 0.0;
    double max_g = 0.0;
    double median_g = 0.0;
};

class SampleStats
{
public:
    static const uint16_t CAPACITY = 500; // piezas por muestreo

    explicit SampleStats(double confidence = 0.95);

    void clear();
    bool add(float grams);  // false si está llena
    bool remove_last();     // deshace la última pieza añadida

    uint16_t count() const { return count_; }
    float last() const { return count_ ? weights_[count_ - 1] : 0.0f; }
    float at(uint16_t i) const { return i < count_ ? weights_[i] : 0.0f; }
    double median() const;

    // Resumen completo; con menos de 2 piezas, desviación y cota a 0.
    SampleSummary summary() const;

    double confidence() const { return confidence_; }

private:
    double confidence_;
    float weights_[CAPACITY];
    uint16_t count_ = 0;
};

} // namespace weigh

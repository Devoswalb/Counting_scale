#pragma once

#include <stdint.h>
#include "sample_stats.h"

// Modelo de conteo por peso (docs/estrategia.md, secciones 3.1 a 3.3).
//
// Para un paquete de k piezas, la diferencia entre el peso neto W y k·μ̂ tiene
// varianza
//     v(k) = k·σ_sup²·(1 + k/m) + σ_bolsa² + σ_balanza²
// y la probabilidad de cada k dado W, con distribución inicial uniforme entre
// 1 y k_max, es
//     P(k | W) ∝ N(W; k·μ̂, v(k))
// con k_max = ⌊(capacidad − tara de la bolsa) / μ̂⌋.

namespace weigh
{

struct ModelConfig
{
    double sd_bag_g = 0.0;      // variación del peso de las bolsas
    double sd_scale_g = 0.05;   // ruido de la balanza
    double capacity_g = 2000.0; // capacidad de la célula
    double bag_tare_g = 0.0;    // peso de la bolsa tarada (reduce la capacidad útil)
};

struct Risks
{
    double short_max = 0.001; // riesgo_corto: P(k < objetivo) máxima de un paquete aceptado
    double over_max = 0.05;   // riesgo_regalo: P(k > objetivo) máxima de un paquete aceptado
};

enum class Verdict : uint8_t
{
    CONFORME, // k̂ = objetivo y los dos riesgos dentro del límite
    FALTAN,   // k̂ < objetivo: añadir objetivo − k̂
    SOBRAN,   // k̂ > objetivo: quitar k̂ − objetivo
    DUDOSO,   // k̂ = objetivo, pero se supera algún riesgo
    INVALIDO  // sin modelo, peso no positivo o fuera de la capacidad
};

struct PackResult
{
    Verdict verdict = Verdict::INVALIDO;
    int32_t k_hat = 0;      // cantidad más probable
    double p_k_hat = 0.0;   // P(k̂ | W): certeza mostrada
    double p_short = 1.0;   // P(k < objetivo | W)
    double p_over = 0.0;    // P(k > objetivo | W)
    int32_t correction = 0; // unidades a añadir (> 0) o quitar (< 0)
};

class CountModel
{
public:
    CountModel() {}
    CountModel(const SampleSummary &sample, const ModelConfig &config);

    // Hace falta una media positiva, σ_sup > 0 y al menos 2 piezas.
    bool valid() const { return valid_; }
    int32_t k_max() const { return k_max_; }
    double variance(int32_t k) const; // v(k)

    // Evalúa un paquete de peso neto W para la cantidad objetivo.
    PackResult evaluate(double net_g, int32_t target, const Risks &risks) const;

    // Probabilidad de que un paquete de exactamente `target` piezas salga
    // CONFORME (la "certeza para la cantidad objetivo" del muestreo).
    double conform_probability(int32_t target, const Risks &risks) const;

    // Mayor objetivo cuya probabilidad de salir CONFORME es al menos
    // min_probability; 0 si ninguno la alcanza.
    int32_t max_viable(const Risks &risks, double min_probability) const;

private:
    bool valid_ = false;
    double mean_ = 0.0;
    double var_piece_ = 0.0; // σ_sup²
    double m_ = 0.0;
    double var_fixed_ = 0.0; // σ_bolsa² + σ_balanza²
    int32_t k_max_ = 0;

    bool accepted(double net_g, int32_t target, const Risks &risks) const;
};

} // namespace weigh

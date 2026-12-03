#pragma once

#include <stdint.h>
#include "sample_stats.h"

// Muestreo pieza a pieza (docs/estrategia.md, sección 3.3).
//
// Recibe las lecturas estables (StabilityDetector) y convierte cada salto en
// un evento:
//
// - Salto positivo con referencia (3 piezas o más): se compara con la mediana
//   de las piezas aceptadas.
//     · entre 0,5 y 1,5 veces la mediana: pieza aceptada;
//     · entre 1,5 y 2,5: probable pieza doble, se pregunta al operario;
//     · fuera de esos márgenes: pieza fuera de rango, se pregunta.
// - Salto positivo sin referencia (primeras piezas): se acepta si supera
//   min_piece_g. Al aceptar la tercera se comprueba que las tres sean
//   coherentes (máx / mín ≤ 1,5); si no, se avisa para repetir el muestreo.
// - Lectura de nuevo cerca del cero de la bandeja: bandeja vaciada; se toma
//   como nuevo cero y el conteo sigue.
// - Lectura negativa (bandeja retirada): se espera a que vuelva al cero.
// - Salto negativo que no llega al cero: si coincide con la última pieza, se
//   deshace (el operario la quitó); si no, se avisa y no cambia la muestra.
//
// Mientras hay una pregunta pendiente, la muestra no cambia; el operario
// responde con resolve(). single_lo, single_hi y double_hi se configuran desde
// el menú (SET SAMPLE 0 LOW / HIGH / DOUBLE, en % de la mediana).

namespace weigh
{

struct SamplerConfig
{
    float min_piece_g = 1.0f;     // salto mínimo para contar una pieza
    float zero_band_g = 1.0f;     // margen alrededor del cero de la bandeja
    float single_lo = 0.5f;       // pieza aceptada: [single_lo, single_hi] × mediana
    float single_hi = 1.5f;
    float double_hi = 2.5f;       // probable doble: (single_hi, double_hi] × mediana
    float first_ratio_max = 1.5f; // primeras 3 piezas: máx / mín admitido
    uint8_t reference_pieces = 3; // piezas necesarias para tener referencia
};

enum class SampleEvent : uint8_t
{
    NONE,               // sin cambio (misma meseta)
    PIECE_ACCEPTED,     // pieza añadida a la muestra
    SUSPECT_DOUBLE,     // pregunta: probable pieza doble
    SUSPECT_RANGE,      // pregunta: pieza fuera de rango
    FIRST_INCONSISTENT, // las primeras piezas no son coherentes: repetir
    PIECE_REMOVED,      // se deshizo la última pieza
    REMOVAL_UNMATCHED,  // se retiró peso que no coincide con la última pieza
    TRAY_OFF,           // bandeja retirada (lectura negativa)
    TRAY_EMPTIED,       // bandeja vaciada: nuevo cero
    PENDING_DECISION    // hay una pregunta sin responder: lectura ignorada
};

enum class Decision : uint8_t
{
    ACCEPT,  // contar el salto como una pieza
    DISCARD  // no incluirlo en la muestra (la pieza va igual al paquete)
};

class Sampler
{
public:
    explicit Sampler(SampleStats *stats, const SamplerConfig &config = SamplerConfig());

    // Empieza un muestreo con la bandeja tarada; `zero_g` es la lectura actual.
    void start(float zero_g);

    // Procesa una lectura estable.
    SampleEvent on_stable(float grams);

    // Responde a la pregunta pendiente (SUSPECT_*). Devuelve false si no hay.
    bool resolve(Decision decision);

    // Cambia los márgenes; vale para las piezas siguientes, la muestra se conserva.
    void set_config(const SamplerConfig &config) { config_ = config; }
    const SamplerConfig &config() const { return config_; }

    bool pending() const { return pending_; }
    float pending_weight() const { return pending_g_; }
    float last_delta() const { return last_delta_; }
    uint16_t pieces() const { return stats_->count(); }

private:
    SampleStats *stats_;
    SamplerConfig config_;
    float zero_g_ = 0.0f;   // cero de la bandeja
    float last_g_ = 0.0f;   // última lectura estable
    bool tray_off_ = false;
    bool pending_ = false;
    float pending_g_ = 0.0f;
    float last_delta_ = 0.0f;

    SampleEvent add_piece(float grams);
};

} // namespace weigh

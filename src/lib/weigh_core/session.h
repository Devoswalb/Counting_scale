#pragma once

#include <stdint.h>
#include "count_model.h"
#include "sample_stats.h"
#include "sampler.h"

// Sesión de muestreo (docs/estrategia.md, sección 3.3): reúne el muestreo pieza
// a pieza, la estadística y el modelo, y mantiene al día lo que ve el operario
// (certeza para la cantidad objetivo y cantidad máxima viable).
//
// Ciclo: IDLE → start() → WAIT_ZERO (hasta la primera lectura estable, que es
// el cero de la bandeja) → ACTIVE ⇄ PENDING (pregunta al operario) →
// finish() → DONE. El operario decide cuándo terminar; finish() lo rechaza con
// menos de min_pieces piezas. Un start() nuevo descarta la muestra anterior.

namespace weigh
{

struct SessionConfig
{
    SamplerConfig sampler;
    ModelConfig model;
    Risks risks;
    int32_t target = 30;              // cantidad objetivo
    uint16_t min_pieces = 20;         // mínimo para terminar el muestreo
    float min_piece_weight_g = 9.0f;  // peso mínimo validado por pieza
    double viable_probability = 0.95; // certeza mínima para "cantidad máxima viable" (por confirmar)
};

enum class SessionState : uint8_t
{
    IDLE,
    WAIT_ZERO,
    ACTIVE,
    PENDING,
    DONE
};

enum class FinishResult : uint8_t
{
    OK,
    TOO_FEW,    // menos de min_pieces
    PENDING,    // hay una pregunta sin responder
    NOT_ACTIVE  // no hay muestreo en marcha
};

struct SessionMetrics
{
    SampleSummary summary;
    bool model_valid = false;
    double certainty = 0.0;     // P(paquete de `target` piezas salga CONFORME)
    int32_t max_viable = 0;     // mayor objetivo con certeza ≥ viable_probability
    bool over_capacity = false; // bolsa + objetivo · μ̂ supera la capacidad
    bool light_pieces = false;  // μ̂ por debajo de min_piece_weight_g
};

class SamplingSession
{
public:
    explicit SamplingSession(const SessionConfig &config = SessionConfig());

    // Empieza un muestreo. Si la lectura ya es estable, `zero_g` es el cero;
    // si no, se toma la primera lectura estable.
    void start(bool stable_now, float zero_g);
    void cancel(); // vuelve a IDLE y descarta la muestra

    SampleEvent on_stable(float grams); // NONE fuera de WAIT_ZERO / ACTIVE / PENDING
    bool resolve(Decision decision);
    FinishResult finish();

    void set_target(int32_t target);
    void set_risks(const Risks &risks);
    void set_model_config(const ModelConfig &model);
    void set_sampler_config(const SamplerConfig &sampler); // márgenes de las preguntas

    SessionState state() const { return state_; }
    const SessionMetrics &metrics() const { return metrics_; }
    const SessionConfig &config() const { return config_; }
    const CountModel &model() const { return model_; }
    uint16_t pieces() const { return stats_.count(); }
    float last_piece_g() const { return stats_.last(); }
    float last_delta() const { return sampler_.last_delta(); } // último salto estable
    uint16_t pieces_missing() const;
    float pending_weight() const { return sampler_.pending_weight(); }
    SampleEvent pending_kind() const { return pending_kind_; } // SUSPECT_DOUBLE o SUSPECT_RANGE
    SampleEvent last_event() const { return last_event_; }
    bool first_inconsistent() const { return first_inconsistent_; }

private:
    SessionConfig config_;
    SampleStats stats_;
    Sampler sampler_;
    CountModel model_;
    SessionMetrics metrics_;
    SessionState state_ = SessionState::IDLE;
    SampleEvent last_event_ = SampleEvent::NONE;
    SampleEvent pending_kind_ = SampleEvent::NONE;
    bool first_inconsistent_ = false;

    void recompute();
};

} // namespace weigh

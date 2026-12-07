#pragma once

#include <stdint.h>

// Conteo a granel de piezas pequeñas y uniformes (etiquetas sueltas):
// docs/estrategia.md, sección 5.2.
//
// No usa el muestreo pieza a pieza: el operario pone n piezas contadas a mano
// todas a la vez y el equipo toma μ̂ = W_ref / n. Como no se pesan de una en
// una, la variación entre piezas no se mide: se usa un CV supuesto (cota
// conservadora, configurable).
//
// Para k piezas, la diferencia entre la lectura W y k·μ̂ tiene varianza
//     v(k) = k·σ²·(1 + k/n) + σ_bal²·(1 + k²/n²),   σ = CV·μ̂
// (piezas del montón, error de μ̂ por las piezas de la muestra y ruido de las
// dos lecturas, la del montón y la de la muestra).
//
// Ampliación de la muestra: cada lectura estable con más piezas que la
// muestra cuya cantidad más probable tiene P(k̂ | W) ≥ absorb_p pasa a ser la
// nueva muestra (n = k̂, W_ref = W). Así la muestra crece sola mientras el
// operario añade piezas poco a poco, y el error de μ̂ baja en cada paso.
// Con montones grandes P(k̂) es pequeña y la lectura solo da la estimación,
// con su margen.
//
//   WAIT_ZERO    bandeja vacía → tared() (la balanza ya tarada)
//   WAIT_SAMPLE  n piezas en la bandeja → set_sample(n, W)
//   COUNTING     cada lectura estable da una estimación (o amplía la muestra)

namespace weigh
{

struct BulkConfig
{
    double cv = 0.03;           // CV supuesto de las piezas
    double sd_scale_g = 0.05;   // ruido de una lectura de la balanza
    double absorb_p = 0.99;     // ampliar la muestra con P(k̂) ≥ absorb_p
    double interval = 0.95;     // confianza del margen mostrado
    double capacity_g = 2000.0; // capacidad de la célula
    int32_t target = 0;         // cantidad objetivo; 0 = sin objetivo
};

enum class BulkState : uint8_t
{
    IDLE,
    WAIT_ZERO,
    WAIT_SAMPLE,
    COUNTING
};

enum class BulkEvent : uint8_t
{
    NONE,
    ESTIMATE,       // nueva estimación (estimate())
    ENLARGED,       // la lectura amplió la muestra
    TARGET_REACHED, // nueva estimación que alcanza el objetivo (una vez)
    EMPTY           // bandeja vacía (menos de media pieza)
};

enum class SampleCheck : uint8_t
{
    OK,
    NOT_WAITING, // no se está esperando la muestra
    BAD_COUNT,   // n = 0
    TOO_LIGHT    // la pieza pesa menos que el ruido de la balanza
};

struct BulkEstimate
{
    bool valid = false;   // false: bandeja vacía o fuera de la capacidad
    float net_g = 0.0f;
    int32_t k_hat = 0;    // cantidad más probable
    double p_k_hat = 0.0; // P(k̂ | W)
    int32_t margin = 0;   // ± piezas con la confianza `interval`
};

// Situación respecto al objetivo de una estimación.
enum class TargetStatus : uint8_t
{
    NONE,    // sin objetivo o estimación no válida
    BELOW,   // faltan (k̂ < objetivo)
    REACHED, // k̂ − margen ≥ objetivo: hay al menos el objetivo
    CLOSE    // k̂ ≥ objetivo, pero el margen no lo asegura
};

class BulkCounter
{
public:
    BulkCounter() {}

    void set_config(const BulkConfig &config) { config_ = config; }
    const BulkConfig &config() const { return config_; }

    void start();   // → WAIT_ZERO (descarta la muestra anterior)
    void tared();   // WAIT_ZERO → WAIT_SAMPLE
    void stop();    // → IDLE
    SampleCheck set_sample(uint16_t n, double net_g); // WAIT_SAMPLE → COUNTING

    BulkEvent on_stable(float net_g);

    BulkState state() const { return state_; }
    uint16_t sample_pieces() const { return n_; }   // n de la muestra vigente
    double piece_g() const { return n_ ? w_ref_ / n_ : 0.0; } // μ̂
    uint16_t enlargements() const { return enlargements_; }
    const BulkEstimate &estimate() const { return estimate_; }
    TargetStatus target_status() const { return status_of(estimate_); }

    // Estimación para un peso dado (con la muestra vigente), sin cambiar nada.
    BulkEstimate evaluate(double net_g) const;
    TargetStatus status_of(const BulkEstimate &e) const;

    // Error relativo (1 σ) de μ̂ con la muestra vigente.
    double piece_rel_error() const;

    // Mayor cantidad total que se espera poder contar exacta con P ≥ absorb_p
    // (la pista "añada hasta ..."); n si la muestra ya no puede crecer.
    int32_t enlarge_limit() const;

    double variance(int32_t k) const; // v(k), en g²

private:
    BulkConfig config_;
    BulkState state_ = BulkState::IDLE;
    uint16_t n_ = 0;
    double w_ref_ = 0.0;
    uint16_t enlargements_ = 0;
    BulkEstimate estimate_;
    bool reached_ = false; // ya se avisó del objetivo

    int32_t k_max() const;
};

} // namespace weigh

#pragma once

#include <stdint.h>

#include "count_model.h"
#include "session.h"

// Conteo de paquetes (docs/estrategia.md, secciones 3.2, 5 y 6.4).
//
// Parte de un muestreo terminado (SessionState::DONE): usa su modelo, su
// objetivo y sus riesgos, también si se cambian durante el conteo.
//
//   WAIT_BAG  bolsa vacía en la bandeja → bag_tared() (la balanza ya tarada)
//   EMPTY     sin paquete: lectura por debajo de media pieza
//   LOADED    paquete en la bandeja; cada lectura estable que se aparta media
//             pieza o más de la anterior es una nueva pesada del mismo paquete
//             (el operario corrige con el paquete encima)
//   VERIFY    el paquete recién retirado toca verificarlo: el operario lo
//             cuenta a mano y responde con submit_k_real()
//
// El paquete se cierra al retirarlo (lectura por debajo de media pieza). Al
// cerrarlo se decide al azar si se verifica: 1 de cada `every`, o 1 de cada
// `boost_every` durante los `boost_span` paquetes siguientes a un fallo.
//
// Cada pesada se entrega al sumidero (registro de campo) cuando ya no puede
// cambiar: al llegar la siguiente pesada, al cerrar el paquete o, si se
// verifica, con el conteo manual.

namespace weigh
{

struct VerifyConfig
{
    uint16_t every = 100;     // 1 de cada N paquetes (0 = sin verificación)
    uint16_t boost_every = 5; // tras un fallo, 1 de cada N...
    uint16_t boost_span = 50; // ...durante estos paquetes
};

enum class PackState : uint8_t
{
    IDLE,
    WAIT_BAG,
    EMPTY,
    LOADED,
    VERIFY
};

enum class PackEvent : uint8_t
{
    NONE,
    WEIGHED,         // nueva pesada evaluada (last())
    CLOSED,          // paquete retirado, sin verificación
    VERIFY_REQUEST,  // paquete retirado: contarlo a mano
    VERIFY_OK,       // el conteo manual coincide
    VERIFY_MISMATCH, // no coincide: alarma y verificación reforzada
    SESSION_LOST     // el muestreo dejó de estar terminado: conteo parado
};

constexpr uint16_t K_REAL_UNKNOWN = 0xFFFF;

struct Weighing
{
    uint16_t package = 0;  // 1, 2, ...
    uint8_t attempt = 0;   // 1 = primera pesada del paquete
    float net_g = 0.0f;
    PackResult result;
    uint16_t settle_ms = 0;
    uint16_t k_real = K_REAL_UNKNOWN;
};

struct PackStats
{
    uint16_t packages = 0; // cerrados
    uint16_t conform = 0;  // por el último veredicto de cada paquete
    uint16_t missing = 0;
    uint16_t extra = 0;
    uint16_t doubtful = 0;
    uint16_t invalid = 0;
    uint16_t corrected = 0; // paquetes con más de una pesada
    uint16_t verified = 0;
    uint16_t mismatches = 0;
    // Del lote, con la última pesada de cada paquete cerrado:
    uint16_t weighed = 0;     // paquetes con pesada
    uint32_t pieces = 0;      // piezas (las contadas a mano si se verificó)
    double weight_sum_g = 0;  // peso neto: suma, mínimo y máximo
    float weight_min_g = 0;
    float weight_max_g = 0;
    double weight_mean_g() const { return weighed ? weight_sum_g / weighed : 0.0; }
};

typedef void (*WeighingSink)(const Weighing &w, void *ctx);

class PackCounter
{
public:
    PackCounter() {}

    void set_sink(WeighingSink sink, void *ctx);
    void set_verify(const VerifyConfig &config) { verify_ = config; }
    const VerifyConfig &verify_config() const { return verify_; }
    void seed(uint32_t seed) { rng_ = seed ? seed : 0x9E3779B9u; }

    // Empieza con el muestreo terminado; false si no lo está o no tiene modelo.
    bool start(const SamplingSession *session);
    void bag_tared();   // WAIT_BAG → EMPTY
    void stop();        // entrega la pesada pendiente y vuelve a IDLE

    PackEvent on_stable(float net_g, uint16_t settle_ms);
    PackEvent submit_k_real(uint16_t k); // solo en VERIFY

    PackState state() const { return state_; }
    uint16_t package() const { return package_; } // el actual o el último
    const Weighing &last() const { return last_; }
    bool has_last() const { return has_last_; }
    const PackStats &stats() const { return stats_; }
    uint16_t verify_every_now() const; // frecuencia vigente (refuerzo incluido)
    uint16_t boost_left() const { return boost_left_; }
    int32_t target() const;

private:
    const SamplingSession *session_ = nullptr;
    PackState state_ = PackState::IDLE;
    VerifyConfig verify_;
    WeighingSink sink_ = nullptr;
    void *sink_ctx_ = nullptr;
    uint32_t rng_ = 0x9E3779B9u;
    uint16_t package_ = 0;
    Weighing last_;
    bool has_last_ = false;  // hay pesada del paquete actual
    bool pending_ = false;   // last_ todavía no entregada
    uint16_t boost_left_ = 0;
    PackStats stats_;

    double half_piece() const;
    void flush();
    void close_package();
    bool pick_for_verification();
    uint32_t next_random();
};

} // namespace weigh

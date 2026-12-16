#pragma once

#include <stdint.h>

#include "lib/weigh_core/packer.h"
#include "lib/weigh_core/sampler.h"
#include "lib/weigh_core/session.h"
#include "log_fs.h"
#include "records.h"
#include "rotating_log.h"

// Registro de campo del muestreo (docs/estrategia.md, sección 6): convierte lo
// que pasa en el muestreo en filas de las tablas sesiones y piezas.
//
//   begin()  al empezar un muestreo: nuevo número de sesión
//   piece()  en cada salto (incluidos los rechazados y las retiradas)
//   end()    al terminar o abandonar el muestreo: fila de la sesión
//   package() cada pesada del conteo de paquetes (sesión: la del último muestreo)
//
// El número de sesión sigue tras reiniciar y tras borrar las tablas: el último
// se guarda aparte, en un archivo que no se borra.
//
// Capacidad (partición de datos de 128 KB): sesiones 2 × 64, piezas 2 × 1024,
// paquetes 2 × 640, lotes 2 × 128.

namespace flog
{

struct SessionContext
{
    const char *fw;
    uint16_t cal_id;
    uint8_t adc_rate;
};

// Fila de pieza que corresponde a un evento del muestreo, si la hay.
bool piece_state_for(weigh::SampleEvent event, PieceState *out);
// Resultado de una pregunta (SUSPECT_DOUBLE o SUSPECT_RANGE) ya respondida.
PieceState piece_state_resolved(weigh::SampleEvent kind, weigh::Decision decision);

// Resumen de un conteo de paquetes (lo arma el modo conteo al pararlo).
struct LotSummary
{
    uint16_t lot = 0;
    uint16_t session = 0;
    uint32_t start_epoch = 0; // 0 sin reloj
    uint32_t end_epoch = 0;
    uint32_t duration_s = 0;
    bool interrupted = false;
    int32_t target = 0;
    weigh::PackStats stats;
    uint16_t m = 0;          // piezas de la muestra
    double unit_g = 0.0;     // peso unitario de la muestra
    double cv = 0.0;         // CV de la muestra (fracción)
};

// Fila de lote de un resumen.
void lot_record_from(const LotSummary &s, LotRecord *out);

class FieldRecorder
{
public:
    static const uint32_t SESSION_SEGMENT = 64;
    static const uint32_t PIECE_SEGMENT = 1024;
    static const uint32_t PACKAGE_SEGMENT = 640;
    static const uint32_t LOT_SEGMENT = 128;

    explicit FieldRecorder(LogFs *fs);

    void init(); // recupera el último número de sesión

    uint16_t begin(uint32_t now_ms, uint32_t epoch);
    bool is_open() const { return open_; }
    uint16_t session_id() const { return session_; }

    bool piece(PieceState state, float weight_g, uint16_t settle_ms, uint32_t now_ms);
    bool end(const weigh::SamplingSession &s, uint32_t now_ms, uint32_t epoch, const SessionContext &ctx,
             bool abandoned);

    // Necesita un muestreo empezado desde el arranque (su número de sesión).
    bool package(const weigh::Weighing &w, uint32_t epoch);
    bool lot(const LotSummary &s);
    // Último lote guardado (0 si no hay ninguno en la tabla).
    uint16_t last_lot();
    // ¿Ya hay una fila con este número de lote?
    bool lot_exists(uint16_t lot);

    RotatingLog &log(Table table);
    bool clear(Table table);
    bool clear_all();

private:
    LogFs *fs_;
    RotatingLog sessions_;
    RotatingLog pieces_;
    RotatingLog packages_;
    RotatingLog lots_;
    uint16_t last_session_ = 0;
    uint16_t session_ = 0;
    bool open_ = false;
    uint32_t start_ms_ = 0;
    uint32_t start_epoch_ = 0;
    uint16_t piece_index_ = 0;

    void save_last_session();
};

} // namespace flog

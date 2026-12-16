#pragma once

#include <stdint.h>

// Registros del registro de campo (docs/estrategia.md, sección 6.2). Tamaño
// fijo y sin relleno: se guardan tal cual en la flash. Pesos en centésimas de
// gramo (cg). Cambiar un registro obliga a cambiar el nombre de su archivo
// (recorder.cpp), para no leer registros viejos con el formato nuevo.

namespace flog
{

enum class Table : uint8_t
{
    SESSIONS,
    PIECES,
    PACKAGES,
    LOTS
};

// Cada salto del muestreo, con su resultado final.
enum class PieceState : uint8_t
{
    OK,                // pieza aceptada
    DOUBLE_COUNTED,    // "¿doble?" y el operario la contó
    DOUBLE_DISCARDED,  // "¿doble?" y la descartó
    RANGE_COUNTED,     // fuera de rango, contada
    RANGE_DISCARDED,   // fuera de rango, descartada
    REMOVED,           // se quitó la última pieza (se descuenta)
    REMOVAL_UNMATCHED, // se quitó peso que no coincide con la última pieza
    TRAY_OFF,          // bandeja retirada
    TRAY_EMPTIED,      // bandeja vaciada: nuevo cero
    INCONSISTENT,      // las primeras piezas no eran coherentes
    COUNT
};

enum class PackageResult : uint8_t
{
    CONFORM,
    MISSING,
    EXTRA,
    DOUBTFUL,
    INVALID,
    COUNT
};

constexpr uint8_t SESSION_OVER_CAPACITY = 1 << 0;
constexpr uint8_t SESSION_LIGHT_PIECES = 1 << 1;
constexpr uint8_t SESSION_MODEL_VALID = 1 << 2;
constexpr uint8_t SESSION_ABANDONED = 1 << 3; // se empezó otro muestreo (o se canceló) sin terminar

constexpr uint16_t K_REAL_NONE = 0xFFFF;

constexpr uint8_t LOT_INTERRUPTED = 1 << 0; // el conteo se paró sin "Fin" (otro modo, muestreo perdido)

#pragma pack(push, 1)

// Un muestreo. Se escribe al terminarlo (o al abandonarlo).
struct SessionRecord
{
    uint16_t session;
    uint32_t start_epoch; // 0 = reloj sin ajustar
    uint32_t end_epoch;
    uint32_t duration_ms;
    char fw[16];
    uint16_t cal_id;      // calibración vigente
    uint16_t target;
    uint32_t risk_short_ppm;
    uint32_t risk_over_ppm;
    uint16_t bag_sd_cg;
    uint16_t piece_lo_pct;
    uint16_t piece_hi_pct;
    uint16_t double_hi_pct;
    uint8_t adc_rate;     // lecturas por segundo del HX711
    uint16_t m;           // piezas en la muestra
    int32_t mean_cg;
    int32_t sd_cg;
    int32_t sd_sup_cg;
    uint16_t cv_bp;       // CV en centésimas de %
    uint16_t certainty_pm; // certeza para el objetivo, en ‰
    uint16_t max_viable;
    uint8_t flags;        // SESSION_*
};

// Un salto durante el muestreo.
struct PieceRecord
{
    uint16_t session;
    uint16_t i;          // orden dentro de la sesión
    uint32_t t_ms;       // desde el inicio de la sesión
    int32_t weight_cg;   // salto estable (negativo si se quitó peso)
    uint16_t settle_ms;  // desde que la lectura se movió hasta que se estabilizó
    uint8_t state;       // PieceState
    uint8_t reserved;
};

// Una pesada de paquete (modo conteo, todavía sin implementar).
struct PackageRecord
{
    uint16_t session;
    uint16_t package;
    uint8_t attempt;     // 1 = primera pesada
    uint8_t result;      // PackageResult
    uint32_t epoch;
    int32_t net_cg;
    uint16_t k_calc;
    uint16_t p_k_bp;     // P(k̂ | W) en centésimas de %
    uint32_t p_short_ppm;
    uint32_t p_over_ppm;
    uint16_t k_real;     // conteo manual, K_REAL_NONE si no hay
    uint16_t settle_ms;
    uint16_t reserved;
};

// Resumen de una sesión de conteo de paquetes, si el operario lo guarda.
// Pesos y piezas con la última pesada de cada paquete.
struct LotRecord
{
    uint16_t lot;          // número de lote (0..9999)
    uint16_t session;      // sesión del muestreo usado
    uint32_t start_epoch;  // 0 si el reloj no estaba ajustado
    uint32_t end_epoch;
    uint32_t duration_s;
    uint16_t packages;
    uint16_t target;
    uint32_t pieces;       // k_real si se verificó, si no k calculada
    int32_t mean_cg;       // peso neto de los paquetes
    int32_t min_cg;
    int32_t max_cg;
    uint16_t conform;
    uint16_t corrected;
    uint16_t doubtful;
    uint16_t verified;
    uint16_t mismatches;
    uint16_t m;            // piezas de la muestra
    int32_t unit_cg;       // peso unitario de la muestra
    uint16_t cv_bp;        // CV de la muestra, centésimas de %
    uint8_t flags;         // LOT_*
    uint8_t reserved;
};

#pragma pack(pop)

static_assert(sizeof(SessionRecord) == 72, "SessionRecord: formato en flash");
static_assert(sizeof(PieceRecord) == 16, "PieceRecord: formato en flash");
static_assert(sizeof(PackageRecord) == 32, "PackageRecord: formato en flash");
static_assert(sizeof(LotRecord) == 56, "LotRecord: formato en flash");
static_assert(sizeof(LotRecord) <= sizeof(SessionRecord), "csv_stream: SessionRecord es el más grande");

} // namespace flog

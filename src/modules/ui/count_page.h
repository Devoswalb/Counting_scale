#pragma once

#include <stdint.h>
#include "menu.h"
#include "lib/weigh_core/packer.h"
#include "lib/weigh_core/session.h"

// Página CONTEO del dashboard: el muestreo pieza a pieza y, con él terminado,
// el conteo de paquetes. Estilo de BALANZA y GRANEL: título y estado arriba,
// el número en grande, línea de detalle y funciones abajo (las elige quien
// llama según la etapa; aquí solo se muestran).
//
//   Fase 1, muestreo (weigh::SamplingSession):
//     NO_SAMPLE     sin muestra                   ---- pz       "Sin muestra"
//     SAMPLING      piezas de una en una          8 pz          Faltan / Max viable
//     QUESTION      pieza doble o fuera de rango  8 pz          "Descartar o contar"
//     SAMPLED       muestreo terminado            objetivo pz   n, CV, máx. viable
//   Fase 2, conteo de paquetes (weigh::PackCounter):
//     BAG           bolsa vacía para tarar        peso en g
//     WAIT_PACKAGE  sin paquete                   paquetes      C F S D
//     PACKAGE       paquete en la bandeja         cantidad pz   paquete y peso
//     VERIFY        contar a mano                 piezas pz     "Cuente a mano"
//   Al parar un conteo con paquetes, hasta responder:
//     LOT           ¿guardar el lote?             número lote   paquetes y peso medio
//
// Solo compone la vista a partir de los datos (se prueba en el PC).

enum class CountStage : uint8_t
{
    NO_SAMPLE,
    SAMPLING,
    QUESTION,
    SAMPLED,
    BAG,
    WAIT_PACKAGE,
    PACKAGE,
    VERIFY,
    LOT
};

// Etapa de la página: la pregunta del lote si está pendiente; si no, la del
// conteo de paquetes si está en marcha; si no, la del muestreo.
CountStage count_stage(const weigh::SamplingSession &session, const weigh::PackCounter &packer,
                       bool lot_pending = false);

typedef struct
{
    long net_mg;     // peso neto (etapa BAG)
    uint16_t entry;  // piezas contadas a mano que marca el operario (VERIFY)
    bool editing;    // editando `entry` (o el lote) con el encoder
    // Pregunta del lote (etapa LOT):
    bool lot_pending;
    uint16_t lot;          // número propuesto
    uint16_t lot_packages;
    float lot_mean_g;
    bool lot_repeated;     // ya hay un lote con ese número
    bool lot_no_clock;     // sin fecha y hora
} CountPageData;

void count_page_format(const weigh::SamplingSession &session, const weigh::PackCounter &packer,
                       const CountPageData &data, const char *const *labels, unsigned count, int selected,
                       MenuView *view);

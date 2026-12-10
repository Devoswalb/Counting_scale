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
    VERIFY
};

// Etapa de la página: la del conteo de paquetes si está en marcha; si no, la
// del muestreo.
CountStage count_stage(const weigh::SamplingSession &session, const weigh::PackCounter &packer);

typedef struct
{
    long net_mg;     // peso neto (etapa BAG)
    uint16_t entry;  // piezas contadas a mano que marca el operario (VERIFY)
    bool editing;    // editando `entry` con el encoder
} CountPageData;

void count_page_format(const weigh::SamplingSession &session, const weigh::PackCounter &packer,
                       const CountPageData &data, const char *const *labels, unsigned count, int selected,
                       MenuView *view);

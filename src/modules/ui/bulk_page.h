#pragma once

#include <stdint.h>
#include "menu.h"
#include "lib/weigh_core/bulk.h"

// Página GRANEL del dashboard: conteo a granel de piezas pequeñas
// (weigh::BulkCounter), con el estilo de la página BALANZA: título y estado
// arriba, el número en grande y las funciones abajo. Las funciones cambian con
// la etapa (las elige quien llama; aquí solo se muestran).
//
//   Detenido   GRANEL      Muestra 30 / ---- pz / Objetivo 5000 (si hay)
//   Tarar      GRANEL   Vacie bandeja / peso en g (debe quedar en cero)
//   Muestra    GRANEL    Ponga piezas / piezas de la muestra (en negativo al editar)
//   Contando   GRANEL  EXACTO 99.9% / 480 pz           (margen 0: conteo exacto)
//              GRANEL      ESTIMADO / ~5000 pz         (margen > 0: estimación)
//
// Línea de detalle (línea 2) al contar: el margen a la izquierda (si es mayor
// que 0) y a la derecha, con objetivo, Faltan / Asegurar / OBJETIVO OK; sin
// objetivo, la pista de la muestra: "Hasta N pz" (la muestra aún puede crecer
// añadiendo piezas poco a poco) o "Pieza x g" (ya no puede crecer).
//
// Solo compone la vista a partir de los datos (se prueba en el PC).

#define BULK_PAGE_WIDTH 20

typedef struct
{
    long net_mg;      // peso neto (etapa Tarar)
    uint16_t entry;   // piezas de la muestra que marca el operario
    bool editing;     // editando `entry` con el encoder
    uint32_t target;  // objetivo configurado (0 = sin objetivo)
} BulkPageData;

void bulk_page_format(const weigh::BulkCounter &counter, const BulkPageData &data, const char *const *labels,
                      unsigned count, int selected, MenuView *view);

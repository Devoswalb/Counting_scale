#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio BULK: conteo a granel de piezas pequeñas y uniformes (etiquetas
// sueltas), con una muestra en bloque (docs/estrategia.md, sección 5.2).
//
//   START BULK 0                empieza (no durante un muestreo)
//   SET BULK 0 TARE 1           tara con la bandeja vacía
//   SET BULK 0 PIECES <n>       las n piezas de la bandeja son la muestra
//                               (fuera de ese paso, solo cambia el n inicial)
//   GET BULK 0                  estimación, margen, muestra y ajustes
//   GET BULK 0 STATE            0 parado, 1 esperando tara, 2 esperando
//                               la muestra, 3 contando
//   GET BULK 0 VALUE            cantidad estimada (0 sin estimación)
//   GET BULK 0 COUNT            piezas de la muestra vigente
//   SET BULK 0 TARGET <n>       avisar al llegar a n con seguridad (0 = no)
//   SET BULK 0 CV <n>           CV supuesto de las piezas, décimas de %
//   SET BULK 0 NOISE <mg>       ruido de una lectura estable de la balanza
//   STOP BULK 0                 termina
//   SAVE BULK 0                 guarda PIECES, CV, NOISE y TARGET
//
// Permitido también en FAULT y E-STOP: no mueve nada.

const DomainOps *domain_bulk_ops(void);

void machine_bulk_handle(const Event &evt);

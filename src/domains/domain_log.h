#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio LOG: registro de campo (docs/estrategia.md, sección 6). Una tabla por
// id: 0 sesiones, 1 piezas, 2 paquetes. Se descargan como CSV desde el
// dashboard web (/datos/sesiones.csv, /datos/piezas.csv, /datos/paquetes.csv).
//
//   GET LOG <id>                filas, capacidad y aviso de casi lleno
//   GET LOG <id> COUNT          filas
//   GET LOG <id> VALUE          % de la capacidad usado
//   GET LOG <id> STATE          1 si la próxima rotación borrará filas antiguas
//   SET LOG <id> DELETE 1       borra la tabla (descargarla antes)
//
// Permitido también en FAULT y E-STOP.

const DomainOps *domain_log_ops(void);

void machine_log_handle(const Event &evt);

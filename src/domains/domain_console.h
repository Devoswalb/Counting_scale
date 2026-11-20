#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio CONSOLE: nivel de mensajes de la consola serie.
//
//   GET CONSOLE 0              nivel actual
//   SET CONSOLE 0 LEVEL <n>    0 SILENT (solo respuestas), 1 QUIET (+ errores),
//                              2 LOG (+ eventos, por defecto), 3 DEBUG (+ trazas)
//   SAVE CONSOLE 0             guarda el nivel como valor de arranque
//
// Permitido también en FAULT y E-STOP: no mueve nada.

// Aplica el nivel guardado (llamar tras persistence_init).
void domain_console_init(void);

const DomainOps *domain_console_ops(void);

void machine_console_handle(const Event &evt);

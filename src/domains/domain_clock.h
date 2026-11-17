#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio CLOCK: reloj de tiempo real.
//
//   GET CLOCK 0                  muestra fecha, hora y fuente (RTC/MANUAL/NOT SET)
//   SET CLOCK 0 2026-11-16       ajusta la fecha (conserva la hora)
//   SET CLOCK 0 22:45:00         ajusta la hora (conserva la fecha); admite HH:MM
//
// Ajustar el reloj está permitido también en FAULT y E-STOP: no mueve nada.

const DomainOps *domain_clock_ops(void);

void machine_clock_handle(const Event &evt);

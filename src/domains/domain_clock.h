#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio CLOCK: reloj de tiempo real.
//
//   GET CLOCK 0                       fecha, hora y fuente (RTC/MANUAL/NOT SET)
//   GET CLOCK 0 <campo>               un campo: YEAR MONTH DAY HOUR MINUTE SECOND
//   SET CLOCK 0 <campo> <valor>       ajusta un campo (lo usa el menú)
//   SET CLOCK 0 2026-11-16            ajusta la fecha (conserva la hora)
//   SET CLOCK 0 22:45:00              ajusta la hora (conserva la fecha); admite HH:MM
//   SET CLOCK 0 "2026-11-16 22:45"    fecha y hora a la vez (segundos a 0)
//
// Si el reloj no está ajustado, los cambios parten de 2000-01-01 00:00:00.
// Ajustar el reloj está permitido también en FAULT y E-STOP: no mueve nada.

const DomainOps *domain_clock_ops(void);

void machine_clock_handle(const Event &evt);

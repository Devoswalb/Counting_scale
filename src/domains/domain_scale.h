#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio SCALE: la balanza.
//
//   GET SCALE 0                 peso neto, si es estable y la fuente (SIM / HX711)
//   GET SCALE 0 VALUE           peso neto en mg
//   GET SCALE 0 STATE           1 si la lectura es estable
//   SET SCALE 0 TARE 1          tara: la lectura actual pasa a ser 0
//   SET SCALE 0 ADD <mg>        solo con el simulador: suma (o resta) peso al plato
//
// Permitido también en FAULT y E-STOP: la balanza no mueve nada.

const DomainOps *domain_scale_ops(void);

void machine_scale_handle(const Event &evt);

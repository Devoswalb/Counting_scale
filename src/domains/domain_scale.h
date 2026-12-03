#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio SCALE: la balanza.
//
//   GET SCALE 0                 peso neto, estable, fuente, fallo y calibración
//   GET SCALE 0 VALUE           peso neto en mg
//   GET SCALE 0 STATE           1 si la lectura es estable
//   GET SCALE 0 RAW             lectura del ADC en cuentas
//   SET SCALE 0 TARE 1          tara: la lectura actual pasa a ser 0
//   SET SCALE 0 CAL <g>         calibra con una masa conocida (bandeja tarada en vacío)
//   SET SCALE 0 FACTOR <n>      factor en cuentas por kg (restaurar uno conocido)
//   SET SCALE 0 ADD <mg>        solo con el simulador: suma (o resta) peso al plato
//   SAVE SCALE 0                guarda la calibración
//
// Permitido también en FAULT y E-STOP: la balanza no mueve nada.

const DomainOps *domain_scale_ops(void);

void machine_scale_handle(const Event &evt);

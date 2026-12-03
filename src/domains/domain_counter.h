#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio COUNTER: contadores de activaciones asignables a una entrada.
//
//   GET COUNTER <n>                 entrada, cuenta y si está en marcha
//   GET COUNTER <n> VALUE           solo la cuenta
//   SET COUNTER <n> INPUT <s>       asigna el sensor s (-1 = ninguno); pone la cuenta a 0
//   SET COUNTER <n> VALUE <v>       fija la cuenta (0 = borrar)
//   STOP COUNTER <n>                pausa (las activaciones no cuentan)
//   START COUNTER <n>               reanuda
//   SAVE COUNTER <n>                guarda las asignaciones de entrada
//
// La cuenta no se guarda nunca: vuelve a 0 al reiniciar. Permitido también en
// FAULT y E-STOP: solo cuenta, no mueve nada.

void domain_counter_init(void); // tras persistence_init y sensor_init

const DomainOps *domain_counter_ops(void);

void machine_counter_handle(const Event &evt);

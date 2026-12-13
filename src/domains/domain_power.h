#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio POWER: apagado del equipo (modules/power/power.h).
//
//   STOP POWER 0           apaga (el pulsador del encoder enciende)
//   SET POWER 0 TIME <min> apagado automático tras <min> minutos sin uso
//                          (0..POWER_AUTO_OFF_MAX_MIN; 0 = desactivado)
//   GET POWER 0            apagado automático y tiempo sin uso
//   GET POWER 0 TIME       solo los minutos
//
// No hay SAVE: TIME se guarda en la NVS al momento. Permitido también en
// FAULT y E-STOP. El STOP global no apaga (no llama a este dominio).

const DomainOps *domain_power_ops(void);

void machine_power_handle(const Event &evt);

#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio MOTOR: motores paso a paso de config/motors.h (MOTOR 0 y MOTOR 1).
//
//   SET MOTOR <id> SPEED <pasos/s>   velocidad máxima (1..50000)
//   SET MOTOR <id> ACCEL <pasos/s²>  aceleración (1..1000000)
//   SET MOTOR <id> POS <pasos>       ir a una posición absoluta
//   SET MOTOR <id> MOVE <pasos>      movimiento relativo (con signo)
//   SET MOTOR <id> RUN 1|-1|0        giro continuo hacia + / - ; 0 = parar con rampa
//   START MOTOR <id>                 giro continuo hacia +
//   STOP MOTOR <id>                  parar con rampa (aborta un homing)
//   SET MOTOR <id> HOME -1|1         homing hacia el final de carrera; al llegar, POS = 0
//   SET MOTOR <id> ORIGIN <pasos>    fija la posición actual sin moverse
//   GET MOTOR <id>                   resumen
//   GET MOTOR <id> POS|SPEED|ACCEL|STATE|HOME
//   SAVE MOTOR <id>                  guarda SPEED, ACCEL y dirección de homing
//
// STOP global, FAULT y E-STOP detienen todos los motores en seco.

// Aplica la configuración persistente (llamar tras persistence_init y motor_init).
void domain_motor_init(void);

const DomainOps *domain_motor_ops(void);

void machine_motor_handle(const Event &evt);

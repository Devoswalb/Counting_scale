#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio OUT: actuadores de config/actuators.h.
//
//   SET OUT <id> STATE 0|1      apagar / encender
//   SET OUT <id> PULSE <ms>     pulso único (solo DIGITAL)
//   SET OUT <id> TIME <ms>      periodo de parpadeo (solo DIGITAL)
//   SET OUT <id> DUTY <%>       duty de parpadeo (DIGITAL) o nivel (PWM)
//   START OUT <id>              parpadear (DIGITAL) / aplicar nivel (PWM)
//   STOP OUT <id>               apagar
//   GET OUT <id> STATE|TIME|DUTY
//   SAVE OUT <id>               guarda TIME y DUTY como valores de arranque
//
// STOP global, FAULT y E-STOP apagan todos los actuadores.

// Aplica la configuración persistente (llamar tras persistence_init y output_init).
void domain_output_init(void);

const DomainOps *domain_output_ops(void);

void machine_output_handle(const Event &evt);

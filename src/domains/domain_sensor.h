#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio SENSOR: sensores de config/sensors.h.
//
//   GET SENSOR <id>                 resumen: tipo, STATE, VALUE, COUNT, umbrales
//   GET SENSOR <id> STATE|VALUE|COUNT|LOW|HIGH
//   SET SENSOR <id> COUNT <n>       pone el contador a n (0 para reiniciar)
//   SET SENSOR <id> LOW <v>         umbral inferior (solo analógicos, LOW <= HIGH)
//   SET SENSOR <id> HIGH <v>        umbral superior (solo analógicos)
//   START SENSOR <id>               monitor: imprime cada cambio de STATE
//   STOP SENSOR <id>                detiene el monitor
//   SAVE SENSOR <id>                guarda los umbrales como valores de arranque
//
// Permitido también en FAULT y E-STOP: los sensores no mueven nada.

// Aplica la configuración persistente (llamar tras persistence_init y sensor_init).
void domain_sensor_init(void);

const DomainOps *domain_sensor_ops(void);

void machine_sensor_handle(const Event &evt);

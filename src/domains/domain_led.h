#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio LED: traduce eventos del núcleo a llamadas del módulo led.
//
//   SET LED <id> DUTY|TIME|STATE <valor>
//   START LED <id> / STOP LED <id>
//   GET LED <id> TIME|DUTY
//   SAVE LED <id>              guarda el tiempo y duty configurados
//   SAVE LED <id> TIME <ms>    cambia el tiempo y lo guarda

// Aplica la configuración persistente a los LEDs (llamar tras persistence_init).
void domain_led_init(void);

const DomainOps *domain_led_ops(void);

void machine_led_handle(const Event &evt);

typedef void (*LedHandler)(const Event &evt);

typedef struct
{
    EventType type;
    ParamType param;
    LedHandler handler;
} LedCommandEntry;

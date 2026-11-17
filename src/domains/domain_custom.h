#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio CUSTOM: textos libres persistentes (nombres, etiquetas de receta...).
//
//   SAVE CUSTOM <id> "texto"   guarda hasta 16 caracteres
//   GET CUSTOM <id>            muestra el texto guardado

const DomainOps *domain_custom_ops(void);

void machine_custom_handle(const Event &evt);

typedef void (*CustomHandler)(const Event &evt);

typedef struct
{
    EventType type;
    ParamType param;
    CustomHandler handler;
} CustomCommandEntry;

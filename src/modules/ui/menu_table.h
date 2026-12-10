#pragma once

#include <pgmspace.h>
#include "menu_types.h"

#define MENU_ITEM_MAX_TOKENS 5
#include "core/model/token_types.h"
#include "core/model/domain_types.h"
#include "core/model/event_types.h"

typedef struct
{
    uint8_t id;
    uint8_t parent;
    MenuItemType type;
    const char *label;
    const char *unit;
    Token tokens[MENU_ITEM_MAX_TOKENS];
} MenuItem;

// Submenús que se abren desde las funciones en pantalla del dashboard.
#define MENU_ID_SCALE 150 // Balanza: peso, tara, calibración, ADC
#define MENU_ID_BULK 170  // Granel: muestra, objetivo, CV, ruido
#define MENU_ID_COUNT 160 // Conteo: objetivo, riesgos, verificación, márgenes

extern const MenuItem menu_table[];
extern const uint8_t menu_table_size;

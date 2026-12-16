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
#define MENU_ID_SETTINGS 2   // Ajustes: Reloj, Sleep, WiFi y Equipo
#define MENU_ID_CLOCK 14     // Ajustes > Reloj: fecha y hora
#define MENU_ID_SLEEP 11     // Ajustes > Sleep: apagado automático (min sin uso)
#define MENU_ID_WIFI 13      // Ajustes > WiFi: encender / apagar
#define MENU_ID_EQUIPMENT 3  // Ajustes > Equipo: parar todo, rearmar, E/S
#define MENU_ID_IO 5         // Ajustes > Equipo > E/S: salidas, sensores, recetas, contadores

extern const MenuItem menu_table[];
extern const uint8_t menu_table_size;

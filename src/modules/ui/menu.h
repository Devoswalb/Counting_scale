#pragma once

#include "menu_types.h"
#include "core/model/param_types.h"

#define MENU_MAX_VISIBLE 4
#define MENU_MAX_DEPTH   5
#define MENU_LINE_LEN 21

#define MENU_ICON_NONE 0
#define MENU_ICON_POWER 1 // símbolo de encendido (círculo abierto con barra)


typedef struct
{
    uint8_t count;
    char lines[MENU_MAX_VISIBLE][MENU_LINE_LEN];
    uint8_t cursor;
    uint8_t show_cursor;

    // Vista de número grande: si `big` no está vacío, la OLED dibuja ese
    // número con la letra más grande que quepa entre la línea 0 y la 3 (o la
    // 2, si la línea 2 tiene texto: línea de detalle), con `big_unit` a su
    // derecha. La OLED no muestra la línea 1; la LCD sí: lleva el mismo número
    // en texto normal. big_hl: número en negativo (se está editando).
    char big[12];
    char big_unit[4];
    uint8_t big_hl;

    // Ícono grande (MENU_ICON_*): la OLED lo dibuja en lugar del número, en
    // el mismo espacio; big_hl lo invierte. La LCD muestra solo las líneas.
    uint8_t icon;

    // Tramo resaltado: columnas hl_col .. hl_col + hl_len - 1 de la línea
    // hl_line, en negativo en la OLED (la LCD muestra el texto tal cual, que
    // ya lleva corchetes). hl_len = 0: nada resaltado.
    uint8_t hl_line;
    uint8_t hl_col;
    uint8_t hl_len;
} MenuView;

void menu_init(void); // menú principal, primer elemento

// Abre el menú directamente en un submenú (p. ej. los ajustes de una página
// del dashboard). Volver desde ahí sale del menú en lugar de subir a la raíz.
void menu_open(uint8_t submenu_id);

// true una sola vez cuando el operario pidió salir del menú: "< Back" o
// izquierda en el primer nivel, o pulsación larga fuera de la edición.
bool menu_take_exit(void);

void menu_input(MenuInputEvent ev);

void menu_render(MenuView *view);
MenuState menu_get_state();







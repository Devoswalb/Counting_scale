#pragma once

#include <stdint.h>
#include "config/display.h"
#include "modules/ui/menu.h"

#define LCD_COLS 20
#define LCD_ROWS 4

// Pantalla local: LCD 20x4 u OLED 128x64, elegida al arrancar según
// DISPLAY_KIND (config/display.h; por defecto, detección por dirección I2C).
// Las dos muestran la misma vista de 4 líneas.

void display_init(void); // tras i2c_bus_init()
void display_render(MenuView *view);
void display_set_dim(bool dim); // atenuar (solo OLED; la LCD no cambia)
void display_power_off(void);   // antes de apagar: pantalla y luz de fondo apagadas

DisplayKind display_kind(void);
const char *display_kind_name(DisplayKind kind);

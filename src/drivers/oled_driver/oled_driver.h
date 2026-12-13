#pragma once

#include <stdint.h>
#include "modules/ui/menu.h"

// OLED 128x64 I2C (SH1106 o SSD1306) con U8g2: 4 líneas de texto de 16 px con
// letra de 6x12 (21 columnas). La línea del cursor se dibuja en negativo.
// Solo se envían por I2C las líneas que cambian.
//
// Vista de pesaje (MenuView::big no vacío): las líneas 0 y 3 en texto y, entre
// ellas, el número con la letra numérica más grande que quepa (logisoso); se
// redibuja la pantalla entera solo cuando algo cambia.

bool oled_init(bool sh1106, uint8_t address);
void oled_render(MenuView *view);
void oled_set_dim(bool dim); // contraste mínimo (protección contra el desgaste)
void oled_power_off(void);   // modo de ahorro del controlador (pantalla apagada)

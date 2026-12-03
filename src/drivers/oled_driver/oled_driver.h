#pragma once

#include <stdint.h>
#include "modules/ui/menu.h"

// OLED 128x64 I2C (SH1106 o SSD1306) con U8g2: 4 líneas de texto de 16 px con
// letra de 6x12 (21 columnas). La línea del cursor se dibuja en negativo.
// Solo se envían por I2C las líneas que cambian.

bool oled_init(bool sh1106, uint8_t address);
void oled_render(MenuView *view);
void oled_set_dim(bool dim); // contraste mínimo (protección contra el desgaste)

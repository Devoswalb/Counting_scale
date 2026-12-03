#pragma once

#include <stdint.h>
#include "config/display.h"

// Elección de la pantalla según qué direcciones I2C responden (lógica pura).

typedef bool (*I2cProbe)(uint8_t address); // true si el dispositivo responde

typedef struct
{
    DisplayKind kind; // LCD_2004, OLED_SH1106, OLED_SSD1306 o NONE
    uint8_t address;  // 0 con NONE
} DisplaySelection;

// configured: DISPLAY_KIND (AUTO o un tipo fijo). oled_controller: el tipo de
// OLED que se usa cuando se detecta una por su dirección.
DisplaySelection display_select(DisplayKind configured, DisplayKind oled_controller, I2cProbe probe);

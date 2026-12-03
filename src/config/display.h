#pragma once

#include <stdint.h>

// Pantalla local. Todas usan el bus I2C (pins.h: SDA 21, SCL 22) y muestran lo
// mismo: 4 líneas de 20 caracteres (menú, dashboard, pantalla inicial, avisos).

enum class DisplayKind : uint8_t
{
    AUTO = 0,     // detectar al arrancar por la dirección I2C
    NONE,         // ninguna encontrada
    LCD_2004,     // LCD 20x4 con adaptador PCF8574 (0x27 / 0x3F), a 5 V: necesita conversor de niveles
    OLED_SH1106,  // OLED 1,3" 128x64 (0x3C / 0x3D), a 3,3 V: directa al ESP32
    OLED_SSD1306, // OLED 0,96" 128x64 (0x3C / 0x3D); la de Wokwi
};

// AUTO: OLED si responde 0x3C o 0x3D; si no, LCD si responde 0x27 o 0x3F.
// Fijar un tipo solo si la detección no sirve.
constexpr DisplayKind DISPLAY_KIND = DisplayKind::AUTO;

// Controlador de la OLED: por I2C no se distingue un SH1106 de un SSD1306.
// Wokwi solo simula el SSD1306; con el SH1106 la imagen sale 2 píxeles
// desplazada (si no se viera, poner OLED_SSD1306 para simular).
constexpr DisplayKind OLED_CONTROLLER = DisplayKind::OLED_SH1106;

// Protección de la OLED (desgaste por imagen fija): se atenúa tras este tiempo
// sin tocar el encoder ni el teclado, y se recupera con una tecla, un aviso o un
// cambio de estado de la máquina. La LCD no se atenúa.
constexpr uint32_t OLED_DIM_MS = 300000; // 5 min

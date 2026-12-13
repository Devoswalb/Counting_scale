#pragma once
#include "modules/display/display.h"

void lcd_init(uint8_t address); // 0x27 o 0x3F (adaptador PCF8574)
void lcd_render(MenuView *view);
void lcd_power_off(void); // sin luz de fondo ni texto

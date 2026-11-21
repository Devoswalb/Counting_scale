#pragma once

#include <stdint.h>
#include "menu.h"

// Páginas del dashboard de la pantalla local (4 líneas de DASH_WIDTH
// caracteres: caben en la LCD 20x4 y en la OLED). Girar el encoder cambia de
// página; pulsar abre el menú (modules/ui/ui.cpp).
//
// 1 Producción: estado y receta, contador principal (el primero con entrada
//   asignada), su ritmo, motores e indicadores W (WiFi) y T (sesión telnet).
//   Con FAULT o E-STOP, el motivo y qué hacer ocupan las líneas 1-3.
// 2 E/S: entradas, salidas, valores analógicos y posición de los motores.
// 3 Sistema: red, señal y telnet, tiempo encendido y hora, motivo del último
//   reinicio.

#define DASH_WIDTH 20

typedef enum
{
    DASH_PRODUCTION = 0,
    DASH_IO,
    DASH_SYSTEM,
    DASH_PAGE_COUNT
} DashboardPage;

void dashboard_render(DashboardPage page, MenuView *view);

// Página siguiente (+1) o anterior (-1), con vuelta.
DashboardPage dashboard_next_page(DashboardPage page, int8_t direction);

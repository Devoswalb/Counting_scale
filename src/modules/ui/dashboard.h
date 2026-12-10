#pragma once

#include <stdint.h>
#include "menu.h"

// Páginas del dashboard de la pantalla local (4 líneas de DASH_WIDTH
// caracteres: caben en la LCD 20x4 y en la OLED). Girar el encoder cambia de
// página (modules/ui/ui.cpp).
//
// Funciones en pantalla: una página puede ofrecer funciones en su última
// línea. Con una sola, pulsar la activa; con dos o más, pulsar entra a elegir
// (girar mueve la marca) y el siguiente pulso activa la elegida. Pulsación
// larga, o 10 s sin tocar, deja de elegir. En una página sin funciones,
// pulsar abre el menú; la pulsación larga lo abre desde cualquier página.
//
// 0 Balanza: peso en grandes; funciones Tara y Ajustes (modules/ui/scale_page.h).
//   La compone ui.cpp, que lee la balanza; dashboard_render no la dibuja.
// 1 Producción: estado y receta, contador principal (el primero con entrada
//   asignada), su ritmo e indicadores W (WiFi) y T (sesión telnet).
//   Con FAULT o E-STOP, el motivo y qué hacer ocupan las líneas 1-3.
// 2 E/S: entradas, salidas y valores analógicos.
// 3 Sistema: red, señal y telnet, tiempo encendido y hora, motivo del último
//   reinicio.

#define DASH_WIDTH 20

typedef enum
{
    DASH_SCALE = 0,
    DASH_PRODUCTION,
    DASH_IO,
    DASH_SYSTEM,
    DASH_PAGE_COUNT
} DashboardPage;

void dashboard_render(DashboardPage page, MenuView *view);

// Página siguiente (+1) o anterior (-1), con vuelta.
DashboardPage dashboard_next_page(DashboardPage page, int8_t direction);

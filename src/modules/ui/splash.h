#pragma once

#include <stdint.h>
#include "modules/ui/menu.h"

// Pantalla inicial: dos líneas de texto que se muestran durante un tiempo al
// arrancar, antes del dashboard. Solo lógica (sin LCD): ui.cpp la dibuja.
//
// Las líneas ocupan las filas centrales de la pantalla (1 y 2), alineadas a la
// izquierda tal como se escriben: los espacios iniciales sirven para centrar.

#define SPLASH_TEXT_MAX 20      // columnas de la LCD
#define SPLASH_MAX_TIME_MS 10000 // pantalla breve; 0 = sin pantalla inicial

// Copia el contenido (los textos se recortan a SPLASH_TEXT_MAX). Un tiempo
// mayor que SPLASH_MAX_TIME_MS se limita a ese máximo.
void splash_configure(const char *line1, const char *line2, uint16_t time_ms);

void splash_start(uint32_t now); // empieza a contar desde `now`
void splash_finish(void);        // la termina antes de tiempo (tecla, cambio de estado)
bool splash_active(uint32_t now);
void splash_render(MenuView *view);

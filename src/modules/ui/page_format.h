#pragma once

#include <stddef.h>
#include "menu.h"

// Piezas comunes de las páginas del dashboard con número grande (BALANZA,
// GRANEL, CONTEO): línea 0 con título y estado, número grande (y su copia en
// texto para la LCD en la línea 1), línea de detalle 2 y funciones en la 3.

#define PAGE_WIDTH 20

// Vista vacía de 4 líneas.
void page_begin(MenuView *view);

// Línea 0: título a la izquierda, estado pegado a la derecha.
void page_title(MenuView *view, const char *title, const char *status);

// Número grande con su unidad; `hl`: en negativo (editándolo). Copia el
// número en la línea 1 para la LCD (entre corchetes si `hl`).
void page_big(MenuView *view, const char *number, const char *unit, bool hl = false);

// Línea 3: funciones de la página; `selected` la marcada (-1: ninguna).
void page_actions(MenuView *view, const char *const *labels, unsigned count, int selected);

// Escribe una línea con formato printf, recortada a PAGE_WIDTH columnas.
#if defined(__GNUC__)
__attribute__((format(printf, 2, 3)))
#endif
void page_line(char *out, const char *format, ...);

// Probabilidad en %, sin redondear a 100.0 lo que no es seguro.
double page_percent(double p);

#pragma once

#include <stddef.h>

// Ancho útil de una línea del menú: la LCD tiene 20 columnas y la primera es
// el cursor '>'.
#define MENU_TEXT_WIDTH 19

// Compone "Etiqueta=  valor unidad" en `out` (tamaño `size`) sin pasar de
// MENU_TEXT_WIDTH columnas. La etiqueta ocupa hasta 8 columnas y el valor se
// alinea a 6; si el número es más largo se acorta la etiqueta, nunca el valor.
// `unit` puede ser nullptr o "".
void menu_format_value_line(char *out, size_t size, const char *label, long value, const char *unit);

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

// `left` a la izquierda y `right` pegado al margen derecho de `width`
// columnas (sin pasar de `size` - 1 caracteres).
void menu_format_left_right(char *out, size_t size, size_t width, const char *left, const char *right);

// Peso en miligramos como gramos con dos decimales (redondeado): 2000000 ->
// "2000.00", -15 -> "-0.02", -4 -> "0.00".
void menu_format_grams(char *out, size_t size, long mg);

// Funciones en pantalla de una página del dashboard, repartidas en `width`
// columnas (un hueco igual para cada una, etiqueta centrada en su hueco).
// `selected` >= 0 marca esa función entre corchetes ("[Tara]") y devuelve en
// hl_col / hl_len el tramo marcado; -1: ninguna marcada (hl_len = 0).
void menu_format_actions(char *out, size_t size, size_t width, const char *const *labels, unsigned count,
                         int selected, unsigned *hl_col, unsigned *hl_len);

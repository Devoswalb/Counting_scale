#include "menu_format.h"

#include <stdio.h>
#include <string.h>

#define LABEL_WIDTH 8

void menu_format_value_line(char *out, size_t size, const char *label, long value, const char *unit)
{
    if (!out || size == 0)
        return;

    // Parte derecha: "=" + valor alineado a 6 + unidad. Cabe siempre en el
    // buffer (un long tiene como mucho 20 caracteres).
    char right[40];
    const bool has_unit = unit && unit[0];
    snprintf(right, sizeof(right), "=%6ld%s%s", value, has_unit ? " " : "", has_unit ? unit : "");

    // La etiqueta se queda con lo que sobre, hasta LABEL_WIDTH columnas.
    const size_t right_len = strlen(right);
    size_t label_width = 0;
    if (right_len < MENU_TEXT_WIDTH)
        label_width = MENU_TEXT_WIDTH - right_len;
    if (label_width > LABEL_WIDTH)
        label_width = LABEL_WIDTH;

    char line[64];
    const size_t label_len = label ? strnlen(label, label_width) : 0;
    memcpy(line, label ? label : "", label_len);
    memset(line + label_len, ' ', label_width - label_len); // alinear el '='
    memcpy(line + label_width, right, right_len + 1);

    // Recorte explícito al tamaño del destino (solo si `size` es menor que el ancho).
    const size_t len = strnlen(line, size - 1);
    memcpy(out, line, len);
    out[len] = '\0';
}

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

void menu_format_left_right(char *out, size_t size, size_t width, const char *left, const char *right)
{
    if (!out || size == 0)
        return;
    const int room = static_cast<int>(width) - static_cast<int>(strlen(left));
    char line[64];
    snprintf(line, sizeof(line), "%s%*s", left, room > 0 ? room : 0, right);
    size_t len = strnlen(line, width);
    if (len > size - 1)
        len = size - 1;
    memcpy(out, line, len);
    out[len] = '\0';
}

void menu_format_grams(char *out, size_t size, long mg)
{
    if (!out || size == 0)
        return;
    // Valor absoluto sin desbordar: se trabaja con unsigned long.
    const unsigned long abs_mg = mg < 0 ? 0UL - static_cast<unsigned long>(mg) : static_cast<unsigned long>(mg);
    snprintf(out, size, "%s%lu.%03lu", mg < 0 ? "-" : "", abs_mg / 1000UL, abs_mg % 1000UL);
}

void menu_format_actions(char *out, size_t size, size_t width, const char *const *labels, unsigned count,
                         int selected, unsigned *hl_col, unsigned *hl_len)
{
    if (hl_col)
        *hl_col = 0;
    if (hl_len)
        *hl_len = 0;
    if (!out || size == 0)
        return;

    char line[64];
    if (width >= sizeof(line))
        width = sizeof(line) - 1;
    memset(line, ' ', width);
    line[width] = '\0';

    if (count > 0 && labels)
    {
        const size_t slot = width / count;
        for (unsigned i = 0; i < count; i++)
        {
            char text[24];
            const bool marked = static_cast<int>(i) == selected;
            snprintf(text, sizeof(text), marked ? "[%s]" : "%s", labels[i] ? labels[i] : "");
            size_t len = strlen(text);
            if (len > slot)
                len = slot;
            const size_t col = i * slot + (slot - len) / 2;
            memcpy(line + col, text, len);
            if (marked && hl_col && hl_len)
            {
                *hl_col = static_cast<unsigned>(col);
                *hl_len = static_cast<unsigned>(len);
            }
        }
    }

    // Sin espacios al final: el driver rellena la línea.
    size_t len = strlen(line);
    while (len > 0 && line[len - 1] == ' ')
        line[--len] = '\0';
    if (len > size - 1)
        len = size - 1;
    memcpy(out, line, len);
    out[len] = '\0';
}

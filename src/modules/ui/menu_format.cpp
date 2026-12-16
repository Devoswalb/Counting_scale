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
    // Valor absoluto sin desbordar: se trabaja con unsigned long. Redondeo a
    // centésimas de gramo; sin signo lo que redondea a cero.
    const unsigned long abs_mg = mg < 0 ? 0UL - static_cast<unsigned long>(mg) : static_cast<unsigned long>(mg);
    const unsigned long cg = (abs_mg + 5UL) / 10UL;
    snprintf(out, size, "%s%lu.%02lu", mg < 0 && cg > 0 ? "-" : "", cg / 100UL, cg % 100UL);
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

    // Huecos iguales si cada etiqueta, con corchetes, cabe en el suyo.
    const size_t slot = count > 0 ? width / count : 0;
    bool slots_fit = count > 0 && labels;
    size_t total = 0; // suma de las etiquetas sin corchetes
    for (unsigned i = 0; labels && i < count; i++)
    {
        const size_t len = strlen(labels[i] ? labels[i] : "");
        total += len;
        if (len + 2 > slot)
            slots_fit = false;
    }

    if (slots_fit)
    {
        for (unsigned i = 0; i < count; i++)
        {
            char text[24];
            const bool marked = static_cast<int>(i) == selected;
            snprintf(text, sizeof(text), marked ? "[%s]" : "%s", labels[i] ? labels[i] : "");
            const size_t len = strlen(text);
            const size_t col = i * slot + (slot - len) / 2;
            memcpy(line + col, text, len);
            if (marked && hl_col && hl_len)
            {
                *hl_col = static_cast<unsigned>(col);
                *hl_len = static_cast<unsigned>(len);
            }
        }
    }
    else if (count > 0 && labels && total + count + 1 <= width)
    {
        // No caben en huecos iguales: repartir el espacio libre entre los
        // count + 1 huecos (al menos 1 cada uno, para los corchetes); lo que
        // sobra, primero a los huecos entre etiquetas. La marca ocupa los
        // espacios de alrededor, así las etiquetas no se mueven al elegir.
        const size_t gaps = count + 1;
        const size_t base = (width - total) / gaps;
        size_t extra = (width - total) % gaps;
        size_t col = base;
        for (unsigned i = 0; i < count; i++)
        {
            if (i > 0)
            {
                col += base;
                if (extra > 0)
                {
                    col++;
                    extra--;
                }
            }
            const size_t len = strlen(labels[i]);
            memcpy(line + col, labels[i], len);
            if (static_cast<int>(i) == selected)
            {
                line[col - 1] = '[';
                line[col + len] = ']';
                if (hl_col && hl_len)
                {
                    *hl_col = static_cast<unsigned>(col - 1);
                    *hl_len = static_cast<unsigned>(len + 2);
                }
            }
            col += len;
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

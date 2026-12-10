#include "scale_page.h"

#include <stdio.h>
#include <string.h>
#include "menu_format.h"

static_assert(SCALE_PAGE_WIDTH < MENU_LINE_LEN, "una línea de la página debe caber en MenuView");

// Copia `text` en una línea de la vista, recortado a SCALE_PAGE_WIDTH.
static void put_line(char *out, const char *text)
{
    const size_t len = strnlen(text, SCALE_PAGE_WIDTH);
    memcpy(out, text, len);
    out[len] = '\0';
}

// `left` a la izquierda y `right` pegado al margen derecho.
static void left_right(char *out, const char *left, const char *right)
{
    const int room = SCALE_PAGE_WIDTH - static_cast<int>(strlen(left));
    char line[64];
    snprintf(line, sizeof(line), "%s%*s", left, room > 0 ? room : 0, right);
    put_line(out, line);
}

static const char *status_text(const ScalePageData &data)
{
    switch (data.status)
    {
    case SCALE_PAGE_DETECTING:
        return "...";
    case SCALE_PAGE_NO_DATA:
    case SCALE_PAGE_SATURATED:
        return "FALLO";
    default:
        break;
    }
    if (data.over)
        return data.simulated ? "SIM SOBRECARGA" : "SOBRECARGA";
    if (data.stable)
        return data.simulated ? "SIM ESTABLE" : "ESTABLE";
    return data.simulated ? "SIM" : "";
}

void scale_page_format(const ScalePageData &data, const char *const *labels, unsigned count, int selected,
                       MenuView *view)
{
    memset(view, 0, sizeof(*view));
    view->count = MENU_MAX_VISIBLE;

    left_right(view->lines[0], "BALANZA", status_text(data));

    switch (data.status)
    {
    case SCALE_PAGE_DETECTING:
        snprintf(view->lines[1], MENU_LINE_LEN, "Buscando HX711...");
        break;
    case SCALE_PAGE_NO_DATA:
        snprintf(view->lines[1], MENU_LINE_LEN, "Fallo de la balanza");
        snprintf(view->lines[2], MENU_LINE_LEN, "HX711 sin lecturas");
        break;
    case SCALE_PAGE_SATURATED:
        snprintf(view->lines[1], MENU_LINE_LEN, "Fallo de la balanza");
        snprintf(view->lines[2], MENU_LINE_LEN, "Sobrecarga o cable");
        break;
    default:
    {
        menu_format_grams(view->big, sizeof(view->big), data.net_mg);
        snprintf(view->big_unit, sizeof(view->big_unit), "g");
        // Para la LCD: el mismo valor en texto, pegado a la derecha.
        char line[64];
        snprintf(line, sizeof(line), "%*s %s", SCALE_PAGE_WIDTH - 2, view->big, view->big_unit);
        put_line(view->lines[2], line);
        break;
    }
    }

    unsigned hl_col = 0, hl_len = 0;
    menu_format_actions(view->lines[3], MENU_LINE_LEN, SCALE_PAGE_WIDTH, labels, count, selected, &hl_col,
                        &hl_len);
    if (hl_len > 0)
    {
        view->hl_line = 3;
        view->hl_col = static_cast<uint8_t>(hl_col);
        view->hl_len = static_cast<uint8_t>(hl_len);
    }
}

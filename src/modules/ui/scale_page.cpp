#include "scale_page.h"

#include <stdio.h>
#include <string.h>
#include "menu_format.h"

static_assert(SCALE_PAGE_WIDTH < MENU_LINE_LEN, "una línea de la página debe caber en MenuView");

static const char *status_text(const ScalePageData &data)
{
    switch (data.status)
    {
    case SCALE_PAGE_DETECTING:
        return "...";
    case SCALE_PAGE_NO_DATA:
    case SCALE_PAGE_SATURATED:
    case SCALE_PAGE_WIRING:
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

    menu_format_left_right(view->lines[0], MENU_LINE_LEN, SCALE_PAGE_WIDTH, "BALANZA", status_text(data));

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
    case SCALE_PAGE_WIRING:
        snprintf(view->lines[1], MENU_LINE_LEN, "Fallo de la balanza");
        snprintf(view->lines[2], MENU_LINE_LEN, "Revisar cableado");
        break;
    default:
    {
        menu_format_grams(view->big, sizeof(view->big), data.net_mg);
        snprintf(view->big_unit, sizeof(view->big_unit), "g");
        // Para la LCD: el mismo valor en texto, pegado a la derecha.
        char number[24];
        snprintf(number, sizeof(number), "%s %s", view->big, view->big_unit);
        menu_format_left_right(view->lines[1], MENU_LINE_LEN, SCALE_PAGE_WIDTH, "", number);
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

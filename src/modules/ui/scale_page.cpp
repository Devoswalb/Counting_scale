#include "scale_page.h"

#include <stdio.h>
#include <string.h>
#include "menu_format.h"
#include "page_format.h"

static_assert(SCALE_PAGE_WIDTH == PAGE_WIDTH, "BALANZA usa el ancho común de las páginas");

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
    page_begin(view);
    page_title(view, "BALANZA", status_text(data));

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
        char grams[12];
        menu_format_grams(grams, sizeof(grams), data.net_mg);
        page_big(view, grams, "g");
        break;
    }
    }

    page_actions(view, labels, count, selected);
}

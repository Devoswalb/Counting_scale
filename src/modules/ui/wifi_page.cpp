#include "wifi_page.h"

#include <stdio.h>
#include "menu_format.h"
#include "page_format.h"

void wifi_page_format(bool on, bool scanning, bool failed, const WifiRow *rows, unsigned count, unsigned first,
                      const char *const *labels, unsigned label_count, int selected, MenuView *view)
{
    page_begin(view);
    page_actions(view, labels, label_count, selected);
    char status[MENU_LINE_LEN];
    if (!on && !scanning)
        page_line(status, "apagado");
    else if (scanning)
        page_line(status, "buscando");
    else if (failed)
        page_line(status, "fallo");
    else
        page_line(status, "%u", count);
    page_title(view, "REDES WIFI", status);

    if (count == 0)
    {
        page_line(view->lines[1], scanning ? "Buscando redes..." : (failed ? "No se pudo buscar" : "Ninguna red"));
        return;
    }

    const unsigned last_first = count > WIFI_PAGE_ROWS ? count - WIFI_PAGE_ROWS : 0;
    if (first > last_first)
        first = last_first;
    for (unsigned i = 0; i < WIFI_PAGE_ROWS && first + i < count; i++)
    {
        const WifiRow &r = rows[first + i];
        char left[MENU_LINE_LEN], right[12];
        snprintf(left, sizeof(left), "%c%.12s", r.mark ? r.mark : ' ', r.ssid ? r.ssid : "");
        snprintf(right, sizeof(right), "%lddB", static_cast<long>(r.rssi));
        menu_format_left_right(view->lines[1 + i], MENU_LINE_LEN, PAGE_WIDTH, left, right);
    }
}

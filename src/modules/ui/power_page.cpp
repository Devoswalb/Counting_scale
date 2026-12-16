#include "power_page.h"

#include "page_format.h"

void power_page_format(PowerBusy busy, bool armed, const char *const *labels, unsigned count, int selected,
                       MenuView *view)
{
    page_begin(view);
    page_title(view, "APAGAR", "");
    if (busy == PowerBusy::BLOCKED)
    {
        page_line(view->lines[1], "Conteo en curso");
        page_line(view->lines[2], "Termine con Fin");
        page_actions(view, labels, count, selected);
        return;
    }
    view->icon = MENU_ICON_POWER;
    const bool off_marked = armed && selected == 0;
    view->big_hl = off_marked ? 1 : 0;

    if (!armed)
        page_line(view->lines[1], "Pulse dos veces");
    else
        page_line(view->lines[1], off_marked ? "Pulse para apagar" : "Pulse para cancelar");
    if (busy == PowerBusy::COUNT)
        page_line(view->lines[2], "Se pierde la muestra");
    else if (busy == PowerBusy::BULK)
        page_line(view->lines[2], "Se pierde el granel");

    page_actions(view, labels, count, selected);
}

void power_warning_format(uint32_t remaining_s, MenuView *view)
{
    page_begin(view);
    page_line(view->lines[0], "APAGADO AUTOMATICO");
    page_line(view->lines[1], "Sin uso: se apaga");
    page_line(view->lines[2], "en %lu s", static_cast<unsigned long>(remaining_s));
    page_line(view->lines[3], "Toque para seguir");
}

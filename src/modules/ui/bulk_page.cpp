#include "bulk_page.h"

#include <stdio.h>
#include <string.h>
#include "menu_format.h"

using weigh::BulkCounter;
using weigh::BulkEstimate;
using weigh::BulkState;
using weigh::TargetStatus;

static_assert(BULK_PAGE_WIDTH < MENU_LINE_LEN, "una línea de la página debe caber en MenuView");

namespace
{
// Probabilidad en %, sin redondear a 100.0 lo que no es seguro.
double shown_percent(double p)
{
    const double pct = p * 100.0;
    return (pct > 99.9 && p < 1.0) ? 99.9 : pct;
}

bool tray_empty(const BulkCounter &c, const BulkEstimate &e)
{
    return !e.valid && e.net_g < 0.5 * c.piece_g();
}

void set_big(MenuView *view, const char *number, const char *unit)
{
    snprintf(view->big, sizeof(view->big), "%s", number);
    snprintf(view->big_unit, sizeof(view->big_unit), "%s", unit);
}

// Línea 1 para la LCD: el número grande en texto, pegado a la derecha.
void lcd_number(MenuView *view)
{
    char text[32];
    if (view->big_hl)
        snprintf(text, sizeof(text), "[%s] %s", view->big, view->big_unit);
    else
        snprintf(text, sizeof(text), "%s %s", view->big, view->big_unit);
    menu_format_left_right(view->lines[1], MENU_LINE_LEN, BULK_PAGE_WIDTH, "", text);
}

void counting(const BulkCounter &c, const BulkPageData &data, MenuView *view, char *status)
{
    const BulkEstimate &e = c.estimate();
    const long target = static_cast<long>(data.target);
    char number[12];

    if (e.valid && e.margin == 0)
    {
        snprintf(status, MENU_LINE_LEN, "EXACTO %.1f%%", shown_percent(e.p_k_hat));
        snprintf(number, sizeof(number), "%ld", static_cast<long>(e.k_hat));
    }
    else if (e.valid)
    {
        snprintf(status, MENU_LINE_LEN, "ESTIMADO");
        snprintf(number, sizeof(number), "~%ld", static_cast<long>(e.k_hat));
    }
    else if (tray_empty(c, e))
    {
        status[0] = '\0';
        snprintf(number, sizeof(number), "0");
    }
    else
    {
        snprintf(status, MENU_LINE_LEN, "FUERA DE RANGO");
        snprintf(number, sizeof(number), "----");
    }
    set_big(view, number, "pz");

    // Detalle: margen a la izquierda; objetivo o pista de la muestra a la derecha.
    char right[24];
    if (target > 0 && e.valid)
    {
        switch (c.status_of(e))
        {
        case TargetStatus::BELOW:
            snprintf(right, sizeof(right), "Faltan %ld", target - static_cast<long>(e.k_hat));
            break;
        case TargetStatus::CLOSE:
            snprintf(right, sizeof(right), "Asegurar +%ld",
                     target + static_cast<long>(e.margin) - static_cast<long>(e.k_hat));
            break;
        default:
            snprintf(right, sizeof(right), "OBJETIVO OK");
            break;
        }
    }
    else if (target > 0)
    {
        snprintf(right, sizeof(right), "Objetivo %ld", target);
    }
    else
    {
        const long limit = static_cast<long>(c.enlarge_limit());
        if (limit > static_cast<long>(c.sample_pieces()))
            snprintf(right, sizeof(right), "Hasta %ld pz", limit);
        else
            snprintf(right, sizeof(right), "Pieza %.4f g", c.piece_g());
    }

    char left[16] = "";
    if (e.valid && e.margin > 0)
    {
        snprintf(left, sizeof(left), "+-%ld pz", static_cast<long>(e.margin));
        if (strlen(left) + 1 + strlen(right) > BULK_PAGE_WIDTH) // sin sitio: el margen sin la unidad
            snprintf(left, sizeof(left), "+-%ld", static_cast<long>(e.margin));
    }
    menu_format_left_right(view->lines[2], MENU_LINE_LEN, BULK_PAGE_WIDTH, left, right);
}
} // namespace

void bulk_page_format(const BulkCounter &c, const BulkPageData &data, const char *const *labels, unsigned count,
                      int selected, MenuView *view)
{
    memset(view, 0, sizeof(*view));
    view->count = MENU_MAX_VISIBLE;

    char status[MENU_LINE_LEN] = "";
    switch (c.state())
    {
    case BulkState::IDLE:
        snprintf(status, sizeof(status), "Muestra %u", static_cast<unsigned>(data.entry));
        set_big(view, "----", "pz");
        if (data.target > 0)
            snprintf(view->lines[2], MENU_LINE_LEN, "Objetivo %lu", static_cast<unsigned long>(data.target));
        break;
    case BulkState::WAIT_ZERO:
    {
        snprintf(status, sizeof(status), "Vacie bandeja");
        char grams[12];
        menu_format_grams(grams, sizeof(grams), data.net_mg);
        set_big(view, grams, "g");
        break;
    }
    case BulkState::WAIT_SAMPLE:
    {
        snprintf(status, sizeof(status), "Ponga piezas");
        char pieces[8];
        snprintf(pieces, sizeof(pieces), "%u", static_cast<unsigned>(data.entry));
        set_big(view, pieces, "pz");
        view->big_hl = data.editing ? 1 : 0;
        break;
    }
    case BulkState::COUNTING:
        counting(c, data, view, status);
        break;
    }
    menu_format_left_right(view->lines[0], MENU_LINE_LEN, BULK_PAGE_WIDTH, "GRANEL", status);
    lcd_number(view);

    unsigned hl_col = 0, hl_len = 0;
    menu_format_actions(view->lines[3], MENU_LINE_LEN, BULK_PAGE_WIDTH, labels, count, selected, &hl_col,
                        &hl_len);
    if (hl_len > 0)
    {
        view->hl_line = 3;
        view->hl_col = static_cast<uint8_t>(hl_col);
        view->hl_len = static_cast<uint8_t>(hl_len);
    }
}

#include "bulk_page.h"

#include <stdio.h>
#include <string.h>
#include "menu_format.h"
#include "page_format.h"

using weigh::BulkCounter;
using weigh::BulkEstimate;
using weigh::BulkState;
using weigh::TargetStatus;

static_assert(BULK_PAGE_WIDTH == PAGE_WIDTH, "GRANEL usa el ancho común de las páginas");

namespace
{
bool tray_empty(const BulkCounter &c, const BulkEstimate &e)
{
    return !e.valid && e.net_g < 0.5 * c.piece_g();
}

void counting(const BulkCounter &c, const BulkPageData &data, MenuView *view, char *status)
{
    const BulkEstimate &e = c.estimate();
    const long target = static_cast<long>(data.target);
    char number[12];

    if (e.valid && e.margin == 0)
    {
        snprintf(status, MENU_LINE_LEN, "EXACTO %.1f%%", page_percent(e.p_k_hat));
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
    page_big(view, number, "pz");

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
        if (strlen(left) + 1 + strlen(right) > PAGE_WIDTH) // sin sitio: el margen sin la unidad
            snprintf(left, sizeof(left), "+-%ld", static_cast<long>(e.margin));
    }
    menu_format_left_right(view->lines[2], MENU_LINE_LEN, PAGE_WIDTH, left, right);
}
} // namespace

void bulk_page_format(const BulkCounter &c, const BulkPageData &data, const char *const *labels, unsigned count,
                      int selected, MenuView *view)
{
    page_begin(view);

    char status[MENU_LINE_LEN] = "";
    switch (c.state())
    {
    case BulkState::IDLE:
        snprintf(status, sizeof(status), "Muestra %u", static_cast<unsigned>(data.entry));
        page_big(view, "----", "pz");
        if (data.target > 0)
            snprintf(view->lines[2], MENU_LINE_LEN, "Objetivo %lu", static_cast<unsigned long>(data.target));
        break;
    case BulkState::WAIT_ZERO:
    {
        snprintf(status, sizeof(status), "Vacie bandeja");
        char grams[12];
        menu_format_grams(grams, sizeof(grams), data.net_mg);
        page_big(view, grams, "g");
        break;
    }
    case BulkState::WAIT_SAMPLE:
    {
        snprintf(status, sizeof(status), "Ponga piezas");
        char pieces[8];
        snprintf(pieces, sizeof(pieces), "%u", static_cast<unsigned>(data.entry));
        page_big(view, pieces, "pz", data.editing);
        break;
    }
    case BulkState::COUNTING:
        counting(c, data, view, status);
        break;
    }
    page_title(view, "GRANEL", status);
    page_actions(view, labels, count, selected);
}

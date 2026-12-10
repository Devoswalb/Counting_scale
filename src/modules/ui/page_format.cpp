#include "page_format.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "menu_format.h"

static_assert(PAGE_WIDTH < MENU_LINE_LEN, "una línea de la página debe caber en MenuView");

void page_begin(MenuView *view)
{
    memset(view, 0, sizeof(*view));
    view->count = MENU_MAX_VISIBLE;
}

void page_title(MenuView *view, const char *title, const char *status)
{
    menu_format_left_right(view->lines[0], MENU_LINE_LEN, PAGE_WIDTH, title, status ? status : "");
}

void page_big(MenuView *view, const char *number, const char *unit, bool hl)
{
    snprintf(view->big, sizeof(view->big), "%s", number);
    snprintf(view->big_unit, sizeof(view->big_unit), "%s", unit);
    view->big_hl = hl ? 1 : 0;

    char text[32];
    snprintf(text, sizeof(text), hl ? "[%s] %s" : "%s %s", view->big, view->big_unit);
    menu_format_left_right(view->lines[1], MENU_LINE_LEN, PAGE_WIDTH, "", text);
}

void page_actions(MenuView *view, const char *const *labels, unsigned count, int selected)
{
    unsigned hl_col = 0, hl_len = 0;
    menu_format_actions(view->lines[3], MENU_LINE_LEN, PAGE_WIDTH, labels, count, selected, &hl_col, &hl_len);
    if (hl_len > 0)
    {
        view->hl_line = 3;
        view->hl_col = static_cast<uint8_t>(hl_col);
        view->hl_len = static_cast<uint8_t>(hl_len);
    }
}

void page_line(char *out, const char *format, ...)
{
    char text[64];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    const size_t len = strnlen(text, PAGE_WIDTH);
    memcpy(out, text, len);
    out[len] = 0;
}

double page_percent(double p)
{
    const double pct = p * 100.0;
    return (pct > 99.9 && p < 1.0) ? 99.9 : pct;
}

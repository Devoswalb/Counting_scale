#include "splash.h"

#include <string.h>

static char lines[2][SPLASH_TEXT_MAX + 1];
static uint16_t duration_ms = 0;
static uint32_t started_at = 0;
static bool running = false;

static void copy_text(char *dst, const char *src)
{
    const size_t len = src ? strnlen(src, SPLASH_TEXT_MAX) : 0;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

void splash_configure(const char *line1, const char *line2, uint16_t time_ms)
{
    copy_text(lines[0], line1);
    copy_text(lines[1], line2);
    duration_ms = time_ms > SPLASH_MAX_TIME_MS ? SPLASH_MAX_TIME_MS : time_ms;
}

void splash_start(uint32_t now)
{
    started_at = now;
    running = duration_ms > 0;
}

void splash_finish(void)
{
    running = false;
}

bool splash_active(uint32_t now)
{
    if (running && now - started_at >= duration_ms)
        running = false;
    return running;
}

void splash_render(MenuView *view)
{
    memset(view, 0, sizeof(*view));
    view->count = MENU_MAX_VISIBLE;
    view->show_cursor = 0;
    // Filas centrales de la pantalla de 4 líneas; las demás quedan vacías.
    memcpy(view->lines[1], lines[0], sizeof(lines[0]));
    memcpy(view->lines[2], lines[1], sizeof(lines[1]));
}

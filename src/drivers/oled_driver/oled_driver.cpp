#include "oled_driver.h"

#include <U8g2lib.h>
#include <string.h>

#define OLED_COLS 21
#define LINE_HEIGHT 16 // 2 páginas de 8 px por línea
#define CONTRAST_NORMAL 255
#define CONTRAST_DIM 8

static U8G2 *oled = nullptr;
static char last_text[MENU_MAX_VISIBLE][OLED_COLS + 1];
static bool last_selected[MENU_MAX_VISIBLE];
static bool drawn = false;

bool oled_init(bool sh1106, uint8_t address)
{
    if (sh1106)
        oled = new U8G2_SH1106_128X64_NONAME_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE);
    else
        oled = new U8G2_SSD1306_128X64_NONAME_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE);
    oled->setI2CAddress(address << 1); // U8g2 usa la dirección de 8 bits
    oled->setBusClock(400000);         // menos tiempo de bus por línea (el DS3231 lo admite)
    if (!oled->begin())
        return false;
    oled->setFont(u8g2_font_6x12_tr);
    oled->setFontPosTop();
    oled->setContrast(CONTRAST_NORMAL);
    oled->clearBuffer();
    oled->sendBuffer();
    drawn = false;
    return true;
}

// Texto de la línea i tal como en la LCD: con cursor, '>' o ' ' delante.
static void format_line(const MenuView *view, uint8_t i, char *out)
{
    memset(out, ' ', OLED_COLS);
    out[OLED_COLS] = '\0';
    if (i >= view->count)
        return;
    const char *src = view->lines[i];
    size_t col = 0;
    if (view->show_cursor)
        out[col++] = (i == view->cursor) ? '>' : ' ';
    for (; *src && col < OLED_COLS; src++)
        out[col++] = *src;
}

void oled_render(MenuView *view)
{
    if (!oled)
        return;
    char text[OLED_COLS + 1];
    for (uint8_t i = 0; i < MENU_MAX_VISIBLE; i++)
    {
        format_line(view, i, text);
        const bool selected = view->show_cursor && i == view->cursor && i < view->count;
        if (drawn && selected == last_selected[i] && strcmp(text, last_text[i]) == 0)
            continue;

        const int y = i * LINE_HEIGHT;
        oled->setDrawColor(selected ? 1 : 0); // fondo: blanco si está seleccionada
        oled->drawBox(0, y, 128, LINE_HEIGHT);
        oled->setDrawColor(selected ? 0 : 1);
        oled->drawStr(0, y + 2, text);
        oled->setDrawColor(1);
        oled->updateDisplayArea(0, i * 2, 16, 2); // solo esta línea (tiles de 8x8)

        memcpy(last_text[i], text, sizeof(text));
        last_selected[i] = selected;
    }
    drawn = true;
}

void oled_set_dim(bool dim)
{
    if (oled)
        oled->setContrast(dim ? CONTRAST_DIM : CONTRAST_NORMAL);
}

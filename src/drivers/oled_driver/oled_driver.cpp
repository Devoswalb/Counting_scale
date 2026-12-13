#include "oled_driver.h"

#include <U8g2lib.h>
#include <stdio.h>
#include <string.h>

#define OLED_COLS 21
#define LINE_HEIGHT 16 // 2 páginas de 8 px por línea
#define CONTRAST_NORMAL 255
#define CONTRAST_DIM 8

static U8G2 *oled = nullptr;
static char last_text[MENU_MAX_VISIBLE][OLED_COLS + 1];
static bool last_selected[MENU_MAX_VISIBLE];
static bool drawn = false;

// Vista de número grande (MenuView::big): línea 0 arriba, línea 3 abajo (y la
// 2 encima de ella si tiene texto) y el número en el hueco que queda.
#define TEXT_FONT u8g2_font_6x12_tr
#define TEXT_CHAR_W 6
#define TEXT_H 12
#define BIG_TOP (TEXT_H + 1)

// Modelos de tamaño fijo: la letra se elige para el número más ancho de cada
// clase, así no cambia de tamaño mientras el valor varía.
#define BIG_TEMPLATE_GRAMS "0000.000"  // 2000.000 g
#define BIG_TEMPLATE_OTHER "~00000"    // ~12345 pz

// Letras de mayor a menor: se usa la primera que quepa. "_tr" (ASCII) y no
// "_tn" (solo números) porque las estimaciones llevan '~'.
static const uint8_t *const BIG_FONTS[] = {
    u8g2_font_logisoso38_tr, u8g2_font_logisoso34_tr, u8g2_font_logisoso30_tr, u8g2_font_logisoso26_tr,
    u8g2_font_logisoso24_tr, u8g2_font_logisoso22_tr, u8g2_font_logisoso20_tr, u8g2_font_logisoso18_tr,
    u8g2_font_logisoso16_tr,
};

static bool big_drawn = false;
static char last_big_sig[128];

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

// Línea de texto en la posición y, con el tramo resaltado en negativo.
static void draw_text_line(const MenuView *view, uint8_t line, int y)
{
    oled->setFont(TEXT_FONT);
    oled->setFontPosTop();
    oled->drawStr(0, y, view->lines[line]);
    if (view->hl_len > 0 && view->hl_line == line)
    {
        oled->setDrawColor(2); // XOR: invierte texto y fondo
        oled->drawBox(view->hl_col * TEXT_CHAR_W, y - 1, view->hl_len * TEXT_CHAR_W, TEXT_H + 1);
        oled->setDrawColor(1);
    }
}

// La letra más grande en la que el número (y el modelo de tamaño fijo) caben
// en el ancho y alto disponibles.
static const uint8_t *pick_big_font(const char *number, const char *templ, int max_w, int max_h)
{
    const size_t n = sizeof(BIG_FONTS) / sizeof(BIG_FONTS[0]);
    for (size_t i = 0; i < n; i++)
    {
        oled->setFont(BIG_FONTS[i]);
        const int w_template = oled->getStrWidth(templ);
        const int w_number = oled->getStrWidth(number);
        const int w = w_template > w_number ? w_template : w_number;
        if (w <= max_w && oled->getAscent() <= max_h)
            return BIG_FONTS[i];
    }
    return BIG_FONTS[n - 1];
}

// Símbolo de encendido centrado en el área: círculo grueso abierto arriba y
// barra vertical. `inverted`: en negativo (a un pulso de apagar).
static void draw_power_icon(int top, int area_h, bool inverted)
{
    const int cx = 64;
    const int cy = top + area_h / 2;
    int r = area_h / 2 - 3;
    if (r > 20)
        r = 20;
    for (int t = 0; t < 3; t++)
        oled->drawCircle(cx, cy, r - t);
    oled->setDrawColor(0); // abertura del círculo arriba
    oled->drawBox(cx - r / 3 - 1, cy - r - 1, 2 * (r / 3) + 3, r / 2 + 1);
    oled->setDrawColor(1);
    oled->drawBox(cx - 1, cy - r - 1, 3, r + 1); // barra
    if (inverted)
    {
        oled->setDrawColor(2);
        oled->drawBox(cx - r - 5, cy - r - 4, 2 * r + 11, 2 * r + 9);
        oled->setDrawColor(1);
    }
}

static void render_big(const MenuView *view)
{
    char sig[sizeof(last_big_sig)];
    snprintf(sig, sizeof(sig), "%s|%s|%s|%s|%s|%u|%u|%u.%u.%u", view->lines[0], view->lines[2], view->lines[3],
             view->big, view->big_unit, view->big_hl, view->icon, view->hl_line, view->hl_col, view->hl_len);
    if (big_drawn && strcmp(sig, last_big_sig) == 0)
        return;

    oled->clearBuffer();
    draw_text_line(view, 0, 0);
    draw_text_line(view, 3, 64 - TEXT_H);
    const bool detail = view->lines[2][0] != '\0';
    if (detail)
        draw_text_line(view, 2, 64 - 2 * TEXT_H);

    // Número pegado a la derecha, con la unidad detrás en letra normal.
    const int unit_w = view->big_unit[0] ? static_cast<int>(strlen(view->big_unit)) * TEXT_CHAR_W + 2 : 0;
    const int big_bottom = 64 - (detail ? 2 : 1) * TEXT_H - 1;
    const int area_h = big_bottom - BIG_TOP;
    if (view->icon == MENU_ICON_POWER)
    {
        draw_power_icon(BIG_TOP, area_h, view->big_hl != 0);
        oled->sendBuffer();
        memcpy(last_big_sig, sig, sizeof(sig));
        big_drawn = true;
        drawn = false;
        return;
    }
    const char *templ = strcmp(view->big_unit, "g") == 0 ? BIG_TEMPLATE_GRAMS : BIG_TEMPLATE_OTHER;
    oled->setFont(pick_big_font(view->big, templ, 128 - unit_w, area_h));
    oled->setFontPosBaseline();
    const int ascent = oled->getAscent();
    const int baseline = BIG_TOP + (area_h - ascent) / 2 + ascent;
    const int number_w = oled->getStrWidth(view->big);
    const int number_x = 128 - unit_w - number_w;
    oled->drawStr(number_x, baseline, view->big);
    if (view->big_hl)
    {
        oled->setDrawColor(2); // XOR: el número en negativo mientras se edita
        oled->drawBox(number_x - 3, baseline - ascent - 2, number_w + 6, ascent + 4);
        oled->setDrawColor(1);
    }
    if (unit_w > 0)
    {
        oled->setFont(TEXT_FONT);
        oled->setFontPosBaseline();
        oled->drawStr(128 - unit_w + 2, baseline, view->big_unit);
    }
    oled->setFont(TEXT_FONT);
    oled->setFontPosTop();
    oled->sendBuffer();

    memcpy(last_big_sig, sig, sizeof(sig));
    big_drawn = true;
    drawn = false; // al volver al texto se redibujan todas las líneas
}

void oled_render(MenuView *view)
{
    if (!oled)
        return;
    if (view->big[0] || view->icon)
    {
        render_big(view);
        return;
    }
    if (big_drawn)
    {
        big_drawn = false;
        oled->clearBuffer(); // borrar el número antes de volver a las líneas
    }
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

void oled_power_off(void)
{
    if (oled)
        oled->setPowerSave(1);
}

void oled_set_dim(bool dim)
{
    if (oled)
        oled->setContrast(dim ? CONTRAST_DIM : CONTRAST_NORMAL);
}

#include "display.h"

#include <Wire.h>
#include "display_select.h"
#include "drivers/lcd_driver/lcd_driver.h"
#include "drivers/oled_driver/oled_driver.h"
#include "modules/console/console.h"

static DisplayKind kind = DisplayKind::NONE;

static bool probe(uint8_t address)
{
    Wire.beginTransmission(address);
    return Wire.endTransmission() == 0;
}

const char *display_kind_name(DisplayKind k)
{
    switch (k)
    {
    case DisplayKind::LCD_2004:
        return "LCD 20x4";
    case DisplayKind::OLED_SH1106:
        return "OLED SH1106";
    case DisplayKind::OLED_SSD1306:
        return "OLED SSD1306";
    case DisplayKind::NONE:
        return "none";
    default:
        return "auto";
    }
}

void display_init(void)
{
    const DisplaySelection sel = display_select(DISPLAY_KIND, OLED_CONTROLLER, probe);
    kind = sel.kind;
    switch (kind)
    {
    case DisplayKind::LCD_2004:
        lcd_init(sel.address);
        break;
    case DisplayKind::OLED_SH1106:
    case DisplayKind::OLED_SSD1306:
        if (!oled_init(kind == DisplayKind::OLED_SH1106, sel.address))
        {
            Console_Print(MSG_ERR, "Display: OLED init failed at 0x%02X", static_cast<unsigned>(sel.address));
            kind = DisplayKind::NONE;
            return;
        }
        break;
    default:
        Console_Print(MSG_ERR, "Display: none found (OLED 0x3C/0x3D, LCD 0x27/0x3F)");
        return;
    }
    Console_Print(MSG_LOG, "Display: %s at 0x%02X", display_kind_name(kind), static_cast<unsigned>(sel.address));
}

void display_render(MenuView *view)
{
    switch (kind)
    {
    case DisplayKind::LCD_2004:
        lcd_render(view);
        break;
    case DisplayKind::OLED_SH1106:
    case DisplayKind::OLED_SSD1306:
        oled_render(view);
        break;
    default:
        break;
    }
}

void display_set_dim(bool dim)
{
    if (kind == DisplayKind::OLED_SH1106 || kind == DisplayKind::OLED_SSD1306)
        oled_set_dim(dim);
}

void display_power_off(void)
{
    if (kind == DisplayKind::LCD_2004)
        lcd_power_off();
    else if (kind == DisplayKind::OLED_SH1106 || kind == DisplayKind::OLED_SSD1306)
        oled_power_off();
}

DisplayKind display_kind(void)
{
    return kind;
}

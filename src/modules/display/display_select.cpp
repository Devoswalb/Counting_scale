#include "display_select.h"

static const uint8_t OLED_ADDRESSES[] = {0x3C, 0x3D};
static const uint8_t LCD_ADDRESSES[] = {0x27, 0x3F};

// Primera dirección que responde; 0 si ninguna.
template <int N>
static uint8_t first_responding(const uint8_t (&addresses)[N], I2cProbe probe)
{
    for (uint8_t address : addresses)
        if (probe && probe(address))
            return address;
    return 0;
}

static bool is_oled(DisplayKind kind)
{
    return kind == DisplayKind::OLED_SH1106 || kind == DisplayKind::OLED_SSD1306;
}

DisplaySelection display_select(DisplayKind configured, DisplayKind oled_controller, I2cProbe probe)
{
    if (!is_oled(oled_controller))
        oled_controller = DisplayKind::OLED_SH1106;

    // Tipo fijado: solo se busca su dirección (si no responde, la habitual).
    if (configured == DisplayKind::LCD_2004)
    {
        const uint8_t address = first_responding(LCD_ADDRESSES, probe);
        return {DisplayKind::LCD_2004, address ? address : LCD_ADDRESSES[0]};
    }
    if (is_oled(configured))
    {
        const uint8_t address = first_responding(OLED_ADDRESSES, probe);
        return {configured, address ? address : OLED_ADDRESSES[0]};
    }

    // AUTO: primero la OLED, después la LCD.
    if (const uint8_t address = first_responding(OLED_ADDRESSES, probe))
        return {oled_controller, address};
    if (const uint8_t address = first_responding(LCD_ADDRESSES, probe))
        return {DisplayKind::LCD_2004, address};
    return {DisplayKind::NONE, 0};
}

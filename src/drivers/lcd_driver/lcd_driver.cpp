
#include "lcd_driver.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <string.h>

static LiquidCrystal_I2C *lcd = nullptr; // se crea con la dirección detectada

// buffer anterior para evitar redibujar todo
static char last_lines[LCD_ROWS][LCD_COLS + 1];

// buffer temporal de línea formateada
static char render_line[LCD_COLS + 1];

void lcd_init(uint8_t address)
{
    lcd = new LiquidCrystal_I2C(address, LCD_COLS, LCD_ROWS);
    lcd->init();
    lcd->backlight();
    lcd->clear();

    // limpiar buffers
    for (uint8_t i = 0; i < LCD_ROWS; i++)
    {
        memset(last_lines[i], 0, sizeof(last_lines[i]));
    }
}

void lcd_power_off(void)
{
    if (!lcd)
        return;
    lcd->noBacklight();
    lcd->noDisplay();
}

// Copia el texto sin su terminador, para conservar el relleno de espacios.
static void copy_padded(char *dst, const char *src, size_t width)
{
    size_t len = strnlen(src, width);
    memcpy(dst, src, len);
}

// Deja en render_line exactamente LCD_COLS caracteres visibles.
static void format_line(MenuView *view, uint8_t i)
{
    memset(render_line, ' ', LCD_COLS);
    render_line[LCD_COLS] = '\0';

    if (i >= view->count)
        return;
    if (view->show_cursor)
    {
        render_line[0] = (i == view->cursor) ? '>' : ' ';
        copy_padded(&render_line[1], view->lines[i], LCD_COLS - 1);
    }
    else
    {
        copy_padded(&render_line[0], view->lines[i], LCD_COLS);
    }
}

void lcd_render(MenuView *view)
{
    if (!lcd)
        return;
    for (uint8_t i = 0; i < LCD_ROWS; i++)
    {
        format_line(view, i);

        // render_line siempre ocupa LCD_COLS caracteres (relleno con espacios),
        // por lo que sobrescribe la línea completa sin borrarla antes.
        // El cursor '>' forma parte del texto: si se mueve, la línea cambia.
        if (strcmp(render_line, last_lines[i]) != 0)
        {
            lcd->setCursor(0, i);
            lcd->print(render_line);

            strcpy(last_lines[i], render_line);
        }
    }
}
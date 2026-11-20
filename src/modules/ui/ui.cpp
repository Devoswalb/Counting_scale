#include "ui.h"

#include <Arduino.h>
#include <stdio.h>
#include "menu.h"
#include "splash.h"
#include "core/model/key_types.h"
#include "drivers/buzzer/buzzer.h"
#include "modules/clock/clock.h"
#include "modules/display/display.h"

#define UI_TIMEOUT_MS 5000     // vuelta al dashboard sin actividad
#define UI_MIN_RENDER_MS 100   // intervalo mínimo entre redibujados
#define UI_REFRESH_MS 500      // refresco periódico (valores que cambian solos)

typedef enum
{
    UI_SPLASH,     // pantalla inicial temporizada
    UI_DASHBOARD,
    UI_MENU
} UiMode;

static UiMode mode = UI_DASHBOARD;
static bool dirty = true;
static uint32_t last_activity = 0;
static uint32_t last_render = 0;

static void dashboard_render(MenuView *view)
{
    const MachineState st = machine_get_state();

    view->count = 4;
    view->cursor = 0;
    view->show_cursor = 0;
    DateTime now;
    if (clock_now(&now))
        datetime_format(&now, view->lines[0], MENU_LINE_LEN); // 19 caracteres
    else
        snprintf(view->lines[0], MENU_LINE_LEN, "Reloj sin ajustar");
    snprintf(view->lines[1], MENU_LINE_LEN, "Estado: %s", machine_state_name(st));
    if (st == MS_FAULT)
        snprintf(view->lines[2], MENU_LINE_LEN, "Fallo: %s", machine_fault_name(machine_get_fault()));
    else if (st == MS_ESTOP)
        snprintf(view->lines[2], MENU_LINE_LEN, "Liberar + RESET");
    else
        snprintf(view->lines[2], MENU_LINE_LEN, " ");
    snprintf(view->lines[3], MENU_LINE_LEN, "OK: menu");
}

static void on_state_change(MachineState previous, MachineState current)
{
    (void)previous;
    (void)current;
    splash_finish();
    mode = UI_DASHBOARD; // mostrar el nuevo estado de inmediato
    dirty = true;
}

static void ui_handle(const Event &evt)
{
    if (evt.type != EVT_KEY_PRESS)
        return;

    buzzer_play(2000, 30, 1);
    last_activity = millis();
    dirty = true;

    // Una tecla durante la pantalla inicial la salta.
    if (mode == UI_SPLASH)
    {
        splash_finish();
        mode = UI_DASHBOARD;
        return;
    }

    // La primera tecla solo despierta el menú.
    if (mode == UI_DASHBOARD)
    {
        mode = UI_MENU;
        return;
    }

    switch (evt.value)
    {
    case KEY_UP:
        menu_input(MENU_UP);
        break;
    case KEY_DOWN:
        menu_input(MENU_DOWN);
        break;
    case KEY_RIGHT:
    case KEY_OK:
        menu_input(MENU_ENTER);
        break;
    case KEY_LONG:
        menu_input(MENU_LONG);
        break;
    case KEY_LEFT:
        menu_input(MENU_BACK);
        break;
    default:
        break;
    }
}

static const DomainOps UI_OPS = {ui_handle, NULL, NULL};

const DomainOps *ui_ops(void)
{
    return &UI_OPS;
}

void ui_init(void)
{
    display_init();
    menu_init();
    machine_add_state_listener(on_state_change);
    last_activity = millis();
    splash_start(last_activity); // contenido aplicado antes por domain_splash_init
    mode = splash_active(last_activity) ? UI_SPLASH : UI_DASHBOARD;
    dirty = true;
}

void ui_update(void)
{
    const uint32_t now = millis();

    if (mode == UI_SPLASH && !splash_active(now))
    {
        mode = UI_DASHBOARD;
        dirty = true;
    }

    if (mode == UI_MENU && menu_get_state() != MENU_STATE_EDIT &&
        now - last_activity > UI_TIMEOUT_MS)
    {
        mode = UI_DASHBOARD;
        dirty = true;
    }

    if (now - last_render >= UI_REFRESH_MS)
        dirty = true;

    if (!dirty || now - last_render < UI_MIN_RENDER_MS)
        return;

    MenuView view;
    if (mode == UI_SPLASH)
        splash_render(&view);
    else if (mode == UI_DASHBOARD)
        dashboard_render(&view);
    else
        menu_render(&view);

    display_render(&view);   // el driver solo escribe las líneas que cambian
    dirty = false;
    last_render = now;
}

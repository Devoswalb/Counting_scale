#include "ui.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include "menu.h"
#include "splash.h"
#include "core/model/key_types.h"
#include "drivers/buzzer/buzzer.h"
#include "modules/clock/clock.h"
#include "modules/display/display.h"
#include "config/machine_config.h"
#include "modules/net/net.h"

#define UI_TIMEOUT_MS 30000    // vuelta al dashboard tras 30 s sin tocar el menú
#define UI_MIN_RENDER_MS 100   // intervalo mínimo entre redibujados
#define UI_REFRESH_MS 500      // refresco periódico (valores que cambian solos)
#define UI_NOTICE_MS 2000      // aviso de comando bloqueado o rechazado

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
static bool dimmed = false;

// Aviso temporal sobre la pantalla actual (comando del menú que no se ejecutó).
static bool notice_active = false;
static uint32_t notice_since = 0;
static char notice_lines[2][MENU_LINE_LEN];

// Actividad del operario o de la máquina: recupera el brillo de la OLED.
static void wake(void)
{
    last_activity = millis();
    if (dimmed)
    {
        display_set_dim(false);
        dimmed = false;
    }
}

static void show_notice(const char *line1, const char *line2)
{
    wake();
    snprintf(notice_lines[0], MENU_LINE_LEN, "%s", line1);
    snprintf(notice_lines[1], MENU_LINE_LEN, "%s", line2);
    notice_active = true;
    notice_since = millis();
    dirty = true;
}

static void notice_render(MenuView *view)
{
    memset(view, 0, sizeof(*view));
    view->count = MENU_MAX_VISIBLE;
    memcpy(view->lines[1], notice_lines[0], MENU_LINE_LEN);
    memcpy(view->lines[2], notice_lines[1], MENU_LINE_LEN);
}

// Resultado de los comandos: solo se avisa de los lanzados desde el menú
// (los de la consola ya tienen su respuesta por el puerto serie).
static void on_command(const Event &evt, CommandResult result)
{
    if (evt.source != EVT_SRC_UI || result == CMD_OK)
        return;

    if (result == CMD_BLOCKED)
    {
        char line1[MENU_LINE_LEN];
        const MachineState st = machine_get_state();
        snprintf(line1, sizeof(line1), "Bloqueado en %s", machine_state_name(st));
        show_notice(line1, st == MS_ESTOP ? "Liberar + RESET" : "Enviar RESET");
    }
    else
    {
        show_notice("Comando rechazado", "Ver consola");
    }
    buzzer_play(400, 150, 1); // tono grave: el comando no se ejecutó
}

// "Receta 0 paso 3" si hay una receta en marcha (consulta por el núcleo).
static bool recipe_status(char *line)
{
    for (uint8_t id = 0; id < CONFIG_RECIPE_COUNT; id++)
    {
        int32_t running = 0, step = 0;
        if (machine_get_param(DOMAIN_RECIPE, id, PARAM_STATE, &running) && running &&
            machine_get_param(DOMAIN_RECIPE, id, PARAM_STEP, &step))
        {
            snprintf(line, MENU_LINE_LEN, "Receta %u paso %ld", static_cast<unsigned>(id), static_cast<long>(step));
            return true;
        }
    }
    return false;
}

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
    else if (!recipe_status(view->lines[2]))
        snprintf(view->lines[2], MENU_LINE_LEN, " ");
    char ip[16];
    if (net_state() == NET_CONNECTED && net_ip(ip, sizeof(ip)))
        snprintf(view->lines[3], MENU_LINE_LEN, "IP %s", ip);
    else
        snprintf(view->lines[3], MENU_LINE_LEN, "OK: menu");
}

static void on_state_change(MachineState previous, MachineState current)
{
    (void)previous;
    (void)current;
    splash_finish();
    notice_active = false;
    wake();
    mode = UI_DASHBOARD; // mostrar el nuevo estado de inmediato
    dirty = true;
}

static void ui_handle(const Event &evt)
{
    if (evt.type != EVT_KEY_PRESS)
        return;

    buzzer_play(2000, 30, 1);
    wake();
    dirty = true;

    // Una tecla cierra el aviso sin llegar al menú.
    if (notice_active)
    {
        notice_active = false;
        return;
    }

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
    machine_add_command_listener(on_command);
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

    if (!dimmed && now - last_activity >= OLED_DIM_MS)
    {
        display_set_dim(true); // solo afecta a la OLED
        dimmed = true;
    }

    if (notice_active && now - notice_since >= UI_NOTICE_MS)
    {
        notice_active = false;
        dirty = true;
    }

    if (now - last_render >= UI_REFRESH_MS)
        dirty = true;

    if (!dirty || now - last_render < UI_MIN_RENDER_MS)
        return;

    MenuView view;
    if (notice_active)
        notice_render(&view);
    else if (mode == UI_SPLASH)
        splash_render(&view);
    else if (mode == UI_DASHBOARD)
        dashboard_render(&view);
    else
        menu_render(&view);

    display_render(&view);   // el driver solo escribe las líneas que cambian
    dirty = false;
    last_render = now;
}

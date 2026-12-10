#include "ui.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "dashboard.h"
#include "menu.h"
#include "menu_table.h"
#include "scale_page.h"
#include "splash.h"
#include "core/model/key_types.h"
#include "core/model/token_types.h"
#include "drivers/buzzer/buzzer.h"
#include "input/command/parser.h"
#include "modules/bulk/bulk_mode.h"
#include "modules/display/display.h"
#include "modules/packing/packing.h"
#include "modules/sampling/sampling.h"
#include "modules/scale/scale.h"
#include "bulk_screen.h"
#include "packing_screen.h"
#include "sampling_screen.h"

#define UI_TIMEOUT_MS 30000    // vuelta al dashboard tras 30 s sin tocar el menú
#define UI_MIN_RENDER_MS 100   // intervalo mínimo entre redibujados
#define UI_REFRESH_MS 500      // refresco periódico (valores que cambian solos)
#define UI_NOTICE_MS 2000      // aviso de comando bloqueado o rechazado
#define UI_ACTION_MS 10000     // deja de elegir función tras 10 s sin tocar

typedef enum
{
    UI_SPLASH,     // pantalla inicial temporizada
    UI_DASHBOARD,
    UI_MENU
} UiMode;

static UiMode mode = UI_DASHBOARD;
static DashboardPage page = DASH_SCALE;

// Función en pantalla elegida con el encoder (-1: no se está eligiendo).
static int8_t action_sel = -1;
static bool dirty = true;
static uint32_t last_activity = 0;
static uint32_t last_render = 0;
static bool dimmed = false;

// Aviso temporal sobre la pantalla actual (comando del menú que no se ejecutó).
static bool notice_active = false;
static uint32_t notice_since = 0;
static char notice_lines[2][MENU_LINE_LEN];

// Muestreo: su pantalla sustituye al dashboard mientras dura (y al terminar,
// hasta pulsar una tecla). Pasa a primer plano cuando cambia la revisión.
static uint32_t sampling_seen_revision = 0;
static uint32_t packing_seen_revision = 0;
static uint32_t bulk_seen_revision = 0;
static_assert(MENU_MAX_VISIBLE == SAMPLING_SCREEN_LINES && MENU_LINE_LEN == SAMPLING_SCREEN_WIDTH + 1,
              "La pantalla de muestreo usa las mismas líneas que el menú");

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

//------------------------------------------------------------
// Funciones en pantalla de las páginas del dashboard
//------------------------------------------------------------

typedef struct
{
    const char *label;
    void (*run)(void);
} PageAction;

// Las funciones pasan por el núcleo como un comando más (el estado de la
// máquina las puede bloquear y el resultado se avisa en pantalla).
static void action_tare(void)
{
    Token tokens[5] = {};
    tokens[0].type = TOKEN_CMD;
    tokens[0].cmd = EVT_SET;
    tokens[1].type = TOKEN_DOMAIN;
    tokens[1].domain = DOMAIN_SCALE;
    tokens[2].type = TOKEN_NUMBER;
    tokens[2].number = 0;
    tokens[3].type = TOKEN_PARAM;
    tokens[3].param = PARAM_TARE;
    tokens[4].type = TOKEN_NUMBER;
    tokens[4].number = 1;
    parser_process_tokens(tokens, 5, EVT_SRC_UI);
}

static void action_scale_settings(void)
{
    menu_open(MENU_ID_SCALE);
    mode = UI_MENU;
}

static const PageAction SCALE_ACTIONS[] = {
    {"Tara", action_tare},
    {"Ajustes", action_scale_settings},
};
#define MAX_PAGE_ACTIONS 4

static uint8_t page_actions(DashboardPage p, const PageAction **actions)
{
    switch (p)
    {
    case DASH_SCALE:
        *actions = SCALE_ACTIONS;
        return sizeof(SCALE_ACTIONS) / sizeof(SCALE_ACTIONS[0]);
    default:
        *actions = nullptr;
        return 0;
    }
}

static void scale_page_render(MenuView *view)
{
    ScalePageData data = {};
    switch (scale_source())
    {
    case SCALE_DETECTING:
        data.status = SCALE_PAGE_DETECTING;
        break;
    default:
        if (scale_error() == SCALE_ERR_NO_DATA)
            data.status = SCALE_PAGE_NO_DATA;
        else if (scale_error() == SCALE_ERR_SATURATED)
            data.status = SCALE_PAGE_SATURATED;
        else
            data.status = SCALE_PAGE_READING;
        break;
    }
    // Estable: la media de la meseta, fija mientras dure (la lectura suelta
    // varía dentro de la banda de estabilidad y haría bailar los mg). En
    // movimiento, la última lectura.
    data.stable = scale_is_stable();
    const float grams = data.stable ? scale_stable_g() : scale_net_g();
    data.net_mg = lroundf(grams * 1000.0f);
    data.simulated = scale_is_simulated();
    data.over = grams > SCALE_CAPACITY_G;

    const PageAction *actions = nullptr;
    uint8_t count = page_actions(DASH_SCALE, &actions);
    if (count > MAX_PAGE_ACTIONS)
        count = MAX_PAGE_ACTIONS;
    const char *labels[MAX_PAGE_ACTIONS];
    for (uint8_t i = 0; i < count; i++)
        labels[i] = actions[i].label;
    scale_page_format(data, labels, count, action_sel, view);
}

// Teclas sobre una página con funciones. Devuelve true si la tecla se consumió.
static bool page_action_key(int32_t key)
{
    const PageAction *actions = nullptr;
    const uint8_t count = page_actions(page, &actions);
    if (count == 0)
        return false;

    if (action_sel >= 0)
    {
        if (key == KEY_DOWN)
            action_sel = static_cast<int8_t>((action_sel + 1) % count);
        else if (key == KEY_UP || key == KEY_LEFT)
            action_sel = static_cast<int8_t>((action_sel + count - 1) % count);
        else if (key == KEY_OK || key == KEY_RIGHT)
        {
            const uint8_t chosen = static_cast<uint8_t>(action_sel);
            action_sel = -1;
            actions[chosen].run();
        }
        else if (key == KEY_LONG)
            action_sel = -1; // dejar de elegir sin activar nada
        return true;
    }

    if (key == KEY_OK)
    {
        if (count == 1)
            actions[0].run();
        else
            action_sel = 0;
        return true;
    }
    return false; // girar cambia de página; la pulsación larga abre el menú
}

static void on_state_change(MachineState previous, MachineState current)
{
    (void)previous;
    splash_finish();
    notice_active = false;
    action_sel = -1;
    wake();
    mode = UI_DASHBOARD; // mostrar el nuevo estado de inmediato
    if (current == MS_FAULT || current == MS_ESTOP)
        page = DASH_PRODUCTION; // el motivo y qué hacer están en la página 1
    dirty = true;
}

static void sampling_render(MenuView *view)
{
    memset(view, 0, sizeof(*view));
    view->count = MENU_MAX_VISIBLE;
    sampling_screen_format(sampling_session(), view->lines);
}

// Teclas sobre la pantalla de muestreo. Devuelve true si la tecla se consumió.
static bool sampling_key(int32_t key)
{
    const weigh::SessionState st = sampling_session().state();
    if (st == weigh::SessionState::PENDING)
    {
        if (key == KEY_OK)
            sampling_decide(false); // pulsar: descartar (lo seguro)
        else if (key == KEY_LONG)
            sampling_decide(true); // mantener: contar
        return true;
    }
    if (st == weigh::SessionState::DONE)
    {
        sampling_acknowledge(); // cualquier tecla vuelve al dashboard
        return true;
    }
    // Durante el muestreo girar no cambia de página; pulsar abre el menú.
    return key == KEY_UP || key == KEY_DOWN || key == KEY_LEFT;
}

static void packing_render(MenuView *view)
{
    memset(view, 0, sizeof(*view));
    view->count = MENU_MAX_VISIBLE;
    packing_screen_format(packing_counter(), packing_entry(), view->lines);
}

// Teclas sobre la pantalla del conteo. Pulsar abre el menú (para terminar),
// salvo al tarar la bolsa y al verificar; girar no cambia de página.
static bool packing_key(int32_t key)
{
    const weigh::PackState st = packing_counter().state();
    if (st == weigh::PackState::VERIFY)
    {
        if (key == KEY_DOWN)
            packing_entry_step(+1);
        else if (key == KEY_UP)
            packing_entry_step(-1);
        else if (key == KEY_OK)
            packing_submit(packing_entry());
        else
            return key == KEY_LEFT;
        return true;
    }
    if (st == weigh::PackState::WAIT_BAG && key == KEY_OK)
    {
        packing_tare_bag();
        return true;
    }
    return key == KEY_UP || key == KEY_DOWN || key == KEY_LEFT;
}

static void bulk_render(MenuView *view)
{
    memset(view, 0, sizeof(*view));
    view->count = MENU_MAX_VISIBLE;
    bulk_screen_format(bulk_counter(), bulk_entry(), view->lines);
}

// Teclas sobre la pantalla del granel: pulsar tara al empezar y toma la
// muestra (girar cambia sus piezas); contando, pulsar abre el menú.
static bool bulk_key(int32_t key)
{
    const weigh::BulkState st = bulk_counter().state();
    if (st == weigh::BulkState::WAIT_ZERO && key == KEY_OK)
    {
        bulk_tare();
        return true;
    }
    if (st == weigh::BulkState::WAIT_SAMPLE)
    {
        if (key == KEY_DOWN)
            bulk_entry_step(+1);
        else if (key == KEY_UP)
            bulk_entry_step(-1);
        else if (key == KEY_OK)
        {
            const BulkTake r = bulk_take_sample(bulk_entry());
            if (r == BulkTake::NOT_STABLE)
                show_notice("Lectura inestable", "Espere y pulse");
            else if (r == BulkTake::TOO_LIGHT)
                show_notice("Pieza muy liviana", "Ponga mas piezas");
        }
        else
            return key == KEY_LEFT;
        return true;
    }
    return key == KEY_UP || key == KEY_DOWN || key == KEY_LEFT;
}

// Pantalla de trabajo, si hay alguna: el conteo antes que el granel y que el
// muestreo (no conviven: empezar uno para los otros).
static bool work_screen_wanted(void)
{
    return packing_screen_wanted() || bulk_screen_wanted() || sampling_screen_wanted();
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

    // En el dashboard, girar cambia de página y pulsar abre el menú.
    if (mode == UI_DASHBOARD)
    {
        if (packing_screen_wanted())
        {
            if (packing_key(evt.value))
                return;
        }
        else if (bulk_screen_wanted())
        {
            if (bulk_key(evt.value))
                return;
        }
        else if (sampling_screen_wanted() && sampling_key(evt.value))
            return;
        else if (!work_screen_wanted() && page_action_key(evt.value))
            return;
        if (evt.value == KEY_DOWN)
            page = dashboard_next_page(page, +1);
        else if (evt.value == KEY_UP || evt.value == KEY_LEFT)
            page = dashboard_next_page(page, -1);
        else
        {
            menu_init(); // el menú abre siempre en su primer nivel
            mode = UI_MENU;
        }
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
    if (menu_take_exit())
        mode = UI_DASHBOARD;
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

    if (action_sel >= 0 && (mode != UI_DASHBOARD || now - last_activity > UI_ACTION_MS))
    {
        action_sel = -1;
        dirty = true;
    }

    if (notice_active && now - notice_since >= UI_NOTICE_MS)
    {
        notice_active = false;
        dirty = true;
    }

    const uint32_t revision = sampling_revision();
    const uint32_t pack_revision = packing_revision();
    const uint32_t blk_revision = bulk_revision();
    if (revision != sampling_seen_revision || pack_revision != packing_seen_revision ||
        blk_revision != bulk_seen_revision)
    {
        sampling_seen_revision = revision;
        packing_seen_revision = pack_revision;
        bulk_seen_revision = blk_revision;
        if (work_screen_wanted() && menu_get_state() != MENU_STATE_EDIT)
        {
            notice_active = false;
            mode = UI_DASHBOARD;
            wake();
        }
        dirty = true;
    }

    if (now - last_render >= UI_REFRESH_MS)
        dirty = true;

    if (!dirty || now - last_render < UI_MIN_RENDER_MS)
        return;

    MenuView view = {};
    if (notice_active)
        notice_render(&view);
    else if (mode == UI_SPLASH)
        splash_render(&view);
    else if (mode == UI_DASHBOARD && packing_screen_wanted())
        packing_render(&view);
    else if (mode == UI_DASHBOARD && bulk_screen_wanted())
        bulk_render(&view);
    else if (mode == UI_DASHBOARD && sampling_screen_wanted())
        sampling_render(&view);
    else if (mode == UI_DASHBOARD && page == DASH_SCALE)
        scale_page_render(&view);
    else if (mode == UI_DASHBOARD)
        dashboard_render(page, &view);
    else
        menu_render(&view);

    display_render(&view);   // el driver solo escribe las líneas que cambian
    dirty = false;
    last_render = now;
}

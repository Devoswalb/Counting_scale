#include "ui.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "dashboard.h"
#include "menu.h"
#include "menu_table.h"
#include "bulk_page.h"
#include "count_page.h"
#include "scale_page.h"
#include "settings_page.h"
#include "power_page.h"
#include "wifi_page.h"
#include "splash.h"
#include "core/model/key_types.h"
#include "core/model/token_types.h"
#include "drivers/buzzer/buzzer.h"
#include "input/command/parser.h"
#include "lib/interface_hmi/accel_input.h"
#include "modules/bulk/bulk_mode.h"
#include "modules/display/display.h"
#include "modules/packing/packing.h"
#include "modules/persistence/persistence.h"
#include "modules/power/power.h"
#include "modules/net/net.h"
#include "modules/sampling/sampling.h"
#include "modules/scale/scale.h"

#define UI_TIMEOUT_MS 30000    // vuelta al dashboard tras 30 s sin tocar el menú
#define UI_MIN_RENDER_MS 100   // intervalo mínimo entre redibujados
#define UI_REFRESH_MS 500      // refresco periódico (valores que cambian solos)
#define UI_NOTICE_MS 2000      // aviso de comando bloqueado o rechazado
#define UI_ACTION_MS 10000     // deja de elegir función tras 10 s sin tocar
#define UI_VALUE_EDIT_MS 30000 // deja de editar un valor tras 30 s sin tocar
#define UI_VALUE_STEP_MAX 10   // paso máximo al girar rápido editando un valor

typedef enum
{
    UI_SPLASH,     // pantalla inicial temporizada
    UI_DASHBOARD,
    UI_MENU,
    UI_WIFI        // redes WiFi disponibles
} UiMode;

static UiMode mode = UI_DASHBOARD;
static DashboardPage page = DASH_SCALE;

// Función en pantalla elegida con el encoder (-1: no se está eligiendo).
static int8_t action_sel = -1;

// Número grande que se puede editar en una página: las piezas de la muestra
// (GRANEL) y las contadas a mano al verificar (CONTEO).
typedef struct
{
    DashboardPage page;
    uint16_t (*get)(void);
    void (*step)(int32_t delta);
    bool (*allowed)(void); // la etapa todavía admite la edición
    int max_step;          // paso máximo al girar rápido (0: UI_VALUE_STEP_MAX)
} ValueTarget;

// Editando (nullptr: no). value_original: el valor al empezar, para
// restaurarlo si se cancela.
static const ValueTarget *value_target = nullptr;
static uint16_t value_original = 0;
static AccelTracker value_acc = {0, 0, 0, 500};

// Lista de redes WiFi: primera fila mostrada y búsqueda vista al dibujar.
static uint8_t wifi_first = 0;
static int wifi_sel = -1; // función marcada en la pantalla WiFi (-1: girar desplaza la lista)
static uint32_t wifi_seen_revision = 0;

// Página APAGAR armada: Apagar marcada, a un pulso de apagar (solo mientras
// se elige la función).
static bool power_armed = false;

// Funciones que piden editar y confirmar: Listo (0) y Cambiar (1).
#define ACTION_TAKE 0
#define ACTION_CHANGE 1

// Etapas vistas en el último refresco: al cambiar, salta a su página.
static weigh::BulkState bulk_seen_state = weigh::BulkState::IDLE;
static CountStage count_seen_stage = CountStage::NO_SAMPLE;

static bool dirty = true;
static uint32_t last_activity = 0;
static uint32_t last_render = 0;
static bool dimmed = false;

// Aviso temporal sobre la pantalla actual (comando del menú que no se ejecutó).
static bool notice_active = false;
static uint32_t notice_since = 0;
static char notice_lines[2][MENU_LINE_LEN];

// Revisiones de los modos: al cambiar (pieza, pesada, estimación...) se redibuja.
static uint32_t sampling_seen_revision = 0;
static uint32_t packing_seen_revision = 0;
static uint32_t bulk_seen_revision = 0;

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

// Recupera el brillo sin contar como uso (el aviso del apagado automático).
static void wake_display_only(void)
{
    display_set_dim(false);
    dimmed = false;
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
        show_notice(line1, st == MS_ESTOP ? "Liberar y rearmar" : "Rearmar en AJUSTES");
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
// máquina las puede bloquear y el resultado se avisa en pantalla):
// "<cmd> <dominio> <id>" o, con parámetro, "<cmd> <dominio> <id> <param> <valor>".
static void run_command(EventType cmd, DomainType domain, int32_t id, ParamType param = PARAM_UNKNOW,
                        int32_t value = 0)
{
    Token tokens[5] = {};
    tokens[0].type = TOKEN_CMD;
    tokens[0].cmd = cmd;
    tokens[1].type = TOKEN_DOMAIN;
    tokens[1].domain = domain;
    tokens[2].type = TOKEN_NUMBER;
    tokens[2].number = id;
    int count = 3;
    if (param != PARAM_UNKNOW)
    {
        tokens[3].type = TOKEN_PARAM;
        tokens[3].param = param;
        tokens[4].type = TOKEN_NUMBER;
        tokens[4].number = value;
        count = 5;
    }
    parser_process_tokens(tokens, count, EVT_SRC_UI);
}

static void open_settings(uint8_t submenu_id)
{
    menu_open(submenu_id);
    mode = UI_MENU;
}

static void start_value_edit(const ValueTarget *target)
{
    value_original = target->get();
    value_target = target;
}

// --- Balanza ---
static void action_tare(void) { run_command(EVT_SET, DOMAIN_SCALE, 0, PARAM_TARE, 1); }
static void action_scale_settings(void) { open_settings(MENU_ID_SCALE); }

// --- Granel ---
static bool bulk_sample_allowed(void) { return bulk_counter().state() == weigh::BulkState::WAIT_SAMPLE; }
static const ValueTarget BULK_VALUE = {DASH_BULK, bulk_entry, bulk_entry_step, bulk_sample_allowed};

static void action_bulk_start(void) { run_command(EVT_START, DOMAIN_BULK, 0); }
static void action_bulk_stop(void) { run_command(EVT_STOP, DOMAIN_BULK, 0); }
static void action_bulk_tare(void) { run_command(EVT_SET, DOMAIN_BULK, 0, PARAM_TARE, 1); }
static void action_bulk_change(void) { start_value_edit(&BULK_VALUE); }
static void action_bulk_settings(void) { open_settings(MENU_ID_BULK); }

// Toma la muestra con las piezas que se ven; si no se puede, lo avisa.
static void action_bulk_take(void)
{
    const BulkTake r = bulk_take_sample(bulk_entry());
    if (r == BulkTake::NOT_STABLE)
        show_notice("Lectura inestable", "Espere y pulse");
    else if (r == BulkTake::TOO_LIGHT)
        show_notice("Pieza muy liviana", "Ponga mas piezas");
}

// --- Conteo: muestreo ---
static void action_sample_start(void) { run_command(EVT_START, DOMAIN_SAMPLE, 0); }
static void action_sample_cancel(void) { sampling_cancel(); }
static void action_sample_discard(void) { sampling_decide(false); }
static void action_sample_accept(void) { sampling_decide(true); }
static void action_count_settings(void) { open_settings(MENU_ID_COUNT); }

static void action_sample_finish(void)
{
    const weigh::SamplingSession &s = sampling_session();
    switch (sampling_finish())
    {
    case weigh::FinishResult::TOO_FEW:
    {
        char line[32];
        snprintf(line, sizeof(line), "Faltan %u (min %u)", static_cast<unsigned>(s.pieces_missing()),
                 static_cast<unsigned>(s.config().min_pieces));
        show_notice("Faltan piezas", line);
        break;
    }
    case weigh::FinishResult::PENDING:
        show_notice("Pieza dudosa", "Responda primero");
        break;
    default:
        break;
    }
}

// --- Conteo: paquetes ---
static bool pack_verify_allowed(void) { return packing_counter().state() == weigh::PackState::VERIFY; }
static const ValueTarget PACK_VALUE = {DASH_COUNT, packing_entry, packing_entry_step, pack_verify_allowed};

static void action_pack_start(void) { run_command(EVT_START, DOMAIN_PACK, 0); }
static void action_pack_stop(void) { run_command(EVT_STOP, DOMAIN_PACK, 0); }
static void action_pack_tare(void) { run_command(EVT_SET, DOMAIN_PACK, 0, PARAM_TARE, 1); }
static void action_pack_submit(void) { packing_submit(packing_entry()); }
static void action_pack_change(void) { start_value_edit(&PACK_VALUE); }

// Lote: Guardar con el número propuesto, Cambiar el número o No guardar.
static const ValueTarget LOT_VALUE = {DASH_COUNT, packing_lot_entry, packing_lot_step, packing_lot_pending, 100};
static void action_lot_save(void) { run_command(EVT_SET, DOMAIN_PACK, 0, PARAM_LOT, packing_lot_entry()); }
static void action_lot_change(void) { start_value_edit(&LOT_VALUE); }
static void action_lot_discard(void) { run_command(EVT_SET, DOMAIN_PACK, 0, PARAM_LOT, -1); }

// --- Ajustes ---
// Lote: Guardar con el número propuesto, Cambiar el número o No guardar.
static const ValueTarget LOT_VALUE = {DASH_COUNT, packing_lot_entry, packing_lot_step, packing_lot_pending, 100};
static void action_lot_save(void) { run_command(EVT_SET, DOMAIN_PACK, 0, PARAM_LOT, packing_lot_entry()); }
static void action_lot_change(void) { start_value_edit(&LOT_VALUE); }
static void action_lot_discard(void) { run_command(EVT_SET, DOMAIN_PACK, 0, PARAM_LOT, -1); }

static void action_clock(void) { open_settings(MENU_ID_CLOCK); }
static void action_equipment(void) { open_settings(MENU_ID_EQUIPMENT); }
// WiFi: busca y muestra las redes disponibles.
static void action_wifi(void)
{
    net_scan(false);
    wifi_first = 0;
    wifi_sel = -1;
    mode = UI_WIFI;
}

// Sleep: directo a editar los minutos del apagado automático.
static void action_sleep(void)
{
    open_settings(MENU_ID_SLEEP);
    menu_input(MENU_ENTER);
}

// Rearmar tras FAULT / E-STOP: RESET, como desde la consola.
static void action_rearm(void)
{
    Token token = {};
    token.type = TOKEN_CMD;
    token.cmd = EVT_RESET;
    parser_process_tokens(&token, 1, EVT_SRC_UI);
}

// --- Apagar ---
// Dos pulsos: el primero arma (Apagar queda marcada), el segundo apaga.
static void action_power_arm(void)
{
    power_armed = true;
    action_sel = 0;
}
static void action_power_cancel(void) { power_armed = false; }
static void action_power_off(void) { run_command(EVT_STOP, DOMAIN_POWER, 0); }
// Con un conteo abierto no se apaga: lleva a CONTEO para terminarlo.
static void action_goto_count(void)
{
    page = DASH_COUNT;
    action_sel = -1;
}

static const PageAction SCALE_ACTIONS[] = {{"Tara", action_tare}, {"Ajustes", action_scale_settings}};
// Con un conteo abierto no se apaga: lleva a CONTEO para terminarlo.
static void action_goto_count(void)
{
    page = DASH_COUNT;
    action_sel = -1;
}

// Granel: las funciones dependen de la etapa.
static const PageAction BULK_IDLE_ACTIONS[] = {{"Iniciar", action_bulk_start}, {"Ajustes", action_bulk_settings}};
static const PageAction BULK_ZERO_ACTIONS[] = {{"Tarar", action_bulk_tare}, {"Terminar", action_bulk_stop}};
static const PageAction BULK_SAMPLE_ACTIONS[] = {
    {"Listo", action_bulk_take}, {"Cambiar", action_bulk_change}, {"Fin", action_bulk_stop}};
static const PageAction BULK_COUNT_ACTIONS[] = {{"Terminar", action_bulk_stop}, {"Ajustes", action_bulk_settings}};

// Conteo: las funciones dependen de la etapa (count_page.h).
static const PageAction COUNT_NO_SAMPLE_ACTIONS[] = {{"Muestrear", action_sample_start}, {"Ajustes", action_count_settings}};
static const PageAction COUNT_SAMPLING_ACTIONS[] = {{"Terminar", action_sample_finish}, {"Cancelar", action_sample_cancel}};
static const PageAction COUNT_QUESTION_ACTIONS[] = {{"Descartar", action_sample_discard}, {"Contar", action_sample_accept}};
static const PageAction COUNT_SAMPLED_ACTIONS[] = {{"Iniciar", action_pack_start}, {"Muestrear", action_sample_start}};
static const PageAction COUNT_BAG_ACTIONS[] = {{"Tarar", action_pack_tare}, {"Terminar", action_pack_stop}};
static const PageAction COUNT_WAIT_ACTIONS[] = {
    {"Tarar", action_pack_tare}, {"Fin", action_pack_stop}, {"Ajustes", action_count_settings}};
static const PageAction COUNT_PACKAGE_ACTIONS[] = {{"Terminar", action_pack_stop}, {"Ajustes", action_count_settings}};
static const PageAction COUNT_VERIFY_ACTIONS[] = {{"Listo", action_pack_submit}, {"Cambiar", action_pack_change}};
static const PageAction COUNT_LOT_ACTIONS[] = {
    {"Guardar", action_lot_save}, {"Cambiar", action_lot_change}, {"No", action_lot_discard}};

// Ajustes: con FAULT o E-STOP, Rearmar primero.
static const PageAction COUNT_LOT_ACTIONS[] = {
    {"Guardar", action_lot_save}, {"Cambiar", action_lot_change}, {"No", action_lot_discard}};
static const PageAction SETTINGS_ACTIONS[] = {
    {"Reloj", action_clock}, {"Sleep", action_sleep}, {"WiFi", action_wifi}};
static const PageAction SETTINGS_FAULT_ACTIONS[] = {{"Rearmar", action_rearm}, {"Equipo", action_equipment}};

static bool machine_stopped(void)
{
    const MachineState st = machine_get_state();
    return st == MS_FAULT || st == MS_ESTOP;
}

static const PageAction POWER_ACTIONS[] = {{"Apagar", action_power_arm}};
static const PageAction POWER_ARMED_ACTIONS[] = {{"Apagar", action_power_off}, {"Cancelar", action_power_cancel}};
static const PageAction POWER_BLOCKED_ACTIONS[] = {{"Ir a conteo", action_goto_count}};

#define MAX_PAGE_ACTIONS 4
static const PageAction POWER_BLOCKED_ACTIONS[] = {{"Ir a conteo", action_goto_count}};
#define ACTIONS(list) (*actions = (list), static_cast<uint8_t>(sizeof(list) / sizeof((list)[0])))

static CountStage current_count_stage(void)
{
    return count_stage(sampling_session(), packing_counter(), packing_lot_pending());
}

static uint8_t page_actions(DashboardPage p, const PageAction **actions)
{
    switch (p)
    {
    case DASH_SCALE:
        return ACTIONS(SCALE_ACTIONS);
    case DASH_BULK:
        switch (bulk_counter().state())
        {
        case weigh::BulkState::WAIT_ZERO:
            return ACTIONS(BULK_ZERO_ACTIONS);
        case weigh::BulkState::WAIT_SAMPLE:
            return ACTIONS(BULK_SAMPLE_ACTIONS);
        case weigh::BulkState::COUNTING:
            return ACTIONS(BULK_COUNT_ACTIONS);
        default:
            return ACTIONS(BULK_IDLE_ACTIONS);
        }
    case DASH_COUNT:
        switch (current_count_stage())
        {
        case CountStage::SAMPLING:
            return ACTIONS(COUNT_SAMPLING_ACTIONS);
        case CountStage::QUESTION:
            return ACTIONS(COUNT_QUESTION_ACTIONS);
        case CountStage::SAMPLED:
            return ACTIONS(COUNT_SAMPLED_ACTIONS);
        case CountStage::BAG:
            return ACTIONS(COUNT_BAG_ACTIONS);
        case CountStage::WAIT_PACKAGE:
            return ACTIONS(COUNT_WAIT_ACTIONS);
        case CountStage::PACKAGE:
            return ACTIONS(COUNT_PACKAGE_ACTIONS);
        case CountStage::VERIFY:
            return ACTIONS(COUNT_VERIFY_ACTIONS);
        case CountStage::LOT:
            return ACTIONS(COUNT_LOT_ACTIONS);
        default:
            return ACTIONS(COUNT_NO_SAMPLE_ACTIONS);
        case CountStage::LOT:
            return ACTIONS(COUNT_LOT_ACTIONS);
        }
    case DASH_SETTINGS:
        if (machine_stopped())
            return ACTIONS(SETTINGS_FAULT_ACTIONS);
        return ACTIONS(SETTINGS_ACTIONS);
    case DASH_POWER:
        if (packing_busy())
            return ACTIONS(POWER_BLOCKED_ACTIONS);
        if (power_armed)
            return ACTIONS(POWER_ARMED_ACTIONS);
        if (packing_busy())
            return ACTIONS(POWER_BLOCKED_ACTIONS);
        return ACTIONS(POWER_ACTIONS);
    default:
        *actions = nullptr;
        return 0;
    }
}

// Etiquetas de las funciones de la página, para darles formato.
static uint8_t page_action_labels(DashboardPage p, const char *labels[MAX_PAGE_ACTIONS])
{
    const PageAction *actions = nullptr;
    uint8_t count = page_actions(p, &actions);
    if (count > MAX_PAGE_ACTIONS)
        count = MAX_PAGE_ACTIONS;
    for (uint8_t i = 0; i < count; i++)
        labels[i] = actions[i].label;
    return count;
}

// Función marcada al dibujar: editando, Cambiar sigue marcada.
static int shown_selection(DashboardPage p)
{
    if (value_target && value_target->page == p)
        return ACTION_CHANGE;
    return action_sel;
}

// Peso para las etapas que lo muestran: la meseta si es estable.
static long shown_net_mg(void)
{
    const float grams = scale_is_stable() ? scale_stable_g() : scale_net_g();
    return lroundf(grams * 1000.0f);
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
        else if (scale_error() == SCALE_ERR_WIRING)
            data.status = SCALE_PAGE_WIRING;
        else
            data.status = SCALE_PAGE_READING;
        break;
    }
    // Estable: la media de la meseta, fija mientras dure (la lectura suelta
    // varía dentro de la banda de estabilidad y haría bailar los mg). En
    // movimiento, la última lectura.
    data.stable = scale_is_stable();
    data.net_mg = shown_net_mg();
    data.simulated = scale_is_simulated();
    data.over = data.net_mg > lroundf(SCALE_CAPACITY_G * 1000.0f);

    const char *labels[MAX_PAGE_ACTIONS];
    const uint8_t count = page_action_labels(DASH_SCALE, labels);
    scale_page_format(data, labels, count, shown_selection(DASH_SCALE), view);
}

static void bulk_page_render(MenuView *view)
{
    BulkPageData data = {};
    data.net_mg = shown_net_mg();
    data.entry = bulk_entry();
    data.editing = value_target == &BULK_VALUE;
    data.target = machine_config_get()->bulk.target;

    const char *labels[MAX_PAGE_ACTIONS];
    const uint8_t count = page_action_labels(DASH_BULK, labels);
    bulk_page_format(bulk_counter(), data, labels, count, shown_selection(DASH_BULK), view);
}

static void count_page_render(MenuView *view)
{
    CountPageData data = {};
    data.net_mg = shown_net_mg();
    data.entry = packing_entry();
    data.editing = value_target == &PACK_VALUE || value_target == &LOT_VALUE;
    data.lot_pending = packing_lot_pending();
    if (data.lot_pending)
    {
        data.lot = packing_lot_entry();
        data.lot_packages = packing_lot_packages();
        data.lot_mean_g = packing_lot_mean_g();
        data.lot_repeated = packing_lot_repeated();
        data.lot_no_clock = !packing_lot_has_clock();
    }

    const char *labels[MAX_PAGE_ACTIONS];
    const uint8_t count = page_action_labels(DASH_COUNT, labels);
    count_page_format(sampling_session(), packing_counter(), data, labels, count, shown_selection(DASH_COUNT),
                      view);
}

static void settings_render(MenuView *view)
{
    const char *labels[MAX_PAGE_ACTIONS];
    const uint8_t count = page_action_labels(DASH_SETTINGS, labels);
    settings_page_render(labels, count, shown_selection(DASH_SETTINGS), view);
}

// Qué se pierde al apagar.
static PowerBusy power_busy(void)
{
    if (packing_busy())
        return PowerBusy::BLOCKED;
    if (current_count_stage() != CountStage::NO_SAMPLE)
        return PowerBusy::COUNT;
    if (packing_busy())
        return PowerBusy::BLOCKED;
    if (bulk_counter().state() != weigh::BulkState::IDLE)
        return PowerBusy::BULK;
    return PowerBusy::NONE;
}

static void power_render(MenuView *view)
{
    const char *labels[MAX_PAGE_ACTIONS];
    const uint8_t count = page_action_labels(DASH_POWER, labels);
    power_page_format(power_busy(), power_armed, labels, count, shown_selection(DASH_POWER), view);
}

// WiFi encendido: lo que se eligió (START / STOP WIFI 0, guardado).
static bool wifi_on(void) { return machine_config_get()->wifi.autostart != 0; }

static uint8_t wifi_labels(const char *labels[2])
{
    labels[0] = wifi_on() ? "Apagar" : "Encender";
    labels[1] = "Buscar";
    return 2;
}

// Encender (sin redes cargadas no hay a cuál conectar: se avisa) o apagar.
static void wifi_toggle(void)
{
    if (wifi_on())
    {
        run_command(EVT_STOP, DOMAIN_WIFI, 0);
        return;
    }
    const WifiConfig &w = machine_config_get()->wifi;
    bool known = false;
    for (uint8_t i = 0; i < CONFIG_WIFI_NETWORKS; i++)
        known = known || wifi_config_ssid(w, i)[0] != '\0';
    if (!known)
    {
        show_notice("Sin redes WiFi", "Carguelas por consola");
        mode = UI_DASHBOARD;
        return;
    }
    run_command(EVT_START, DOMAIN_WIFI, 0);
}

// Lista de redes: la búsqueda de net, con la marca de la red en uso y de las
// conocidas.
static void wifi_render(MenuView *view)
{
    WifiRow rows[NET_SCAN_MAX];
    const uint8_t count = net_scan_count();
    const WifiConfig &w = machine_config_get()->wifi;
    for (uint8_t i = 0; i < count; i++)
    {
        const NetScanEntry *e = net_scan_entry(i);
        char mark = ' ';
        if (net_state() == NET_CONNECTED && strcmp(e->ssid, net_ssid()) == 0)
            mark = '>';
        else
            for (uint8_t k = 0; k < CONFIG_WIFI_NETWORKS; k++)
                if (wifi_config_ssid(w, k)[0] && strcmp(wifi_config_ssid(w, k), e->ssid) == 0)
                    mark = '*';
        rows[i] = {e->ssid, e->rssi, mark};
    }
    const NetScanState st = net_scan_state();
    const char *labels[2];
    const uint8_t label_count = wifi_labels(labels);
    wifi_page_format(wifi_on(), st == NET_SCAN_RUNNING, st == NET_SCAN_FAILED, rows, count, wifi_first, labels,
                     label_count, wifi_sel, view);
}

// Teclas en la pantalla WiFi. Sin función marcada: girar desplaza la lista,
// pulsar marca la primera función, la pulsación larga vuelve al dashboard.
// Con función marcada: girar la cambia, pulsar la ejecuta, la pulsación larga
// la desmarca.
static void wifi_key(int32_t key)
{
    if (wifi_sel >= 0)
    {
        if (key == KEY_DOWN || key == KEY_UP)
            wifi_sel = wifi_sel == 0 ? 1 : 0;
        else if (key == KEY_OK || key == KEY_RIGHT)
        {
            if (wifi_sel == 0)
                wifi_toggle();
            else
            {
                net_scan(false);
                wifi_first = 0;
            }
            wifi_sel = -1;
        }
        else if (key == KEY_LONG || key == KEY_LEFT)
            wifi_sel = -1;
        return;
    }
    const uint8_t count = net_scan_count();
    const uint8_t last_first = count > WIFI_PAGE_ROWS ? count - WIFI_PAGE_ROWS : 0;
    if (key == KEY_DOWN && wifi_first < last_first)
        wifi_first++;
    else if (key == KEY_UP && wifi_first > 0)
        wifi_first--;
    else if (key == KEY_OK || key == KEY_RIGHT)
        wifi_sel = 0;
    else if (key == KEY_LONG || key == KEY_LEFT)
        mode = UI_DASHBOARD;
}

// Teclas mientras se edita el número de la página. Girar cambia el valor;
// pulsar lo confirma y deja marcada Listo (otro pulso lo usa); la pulsación
// larga cancela y restaura el anterior.
static void value_edit_key(int32_t key)
{
    if (key == KEY_DOWN || key == KEY_UP)
    {
        const int max_step = value_target->max_step > 0 ? value_target->max_step : UI_VALUE_STEP_MAX;
        const int step = accel_update(&value_acc, static_cast<uint8_t>(key), 1, max_step);
        value_target->step(key == KEY_DOWN ? step : -step);
    }
    else if (key == KEY_OK || key == KEY_RIGHT)
    {
        value_target = nullptr;
        action_sel = ACTION_TAKE;
    }
    else if (key == KEY_LONG || key == KEY_LEFT)
    {
        value_target->step(static_cast<int32_t>(value_original) - static_cast<int32_t>(value_target->get()));
        value_target = nullptr;
    }
}

// Teclas sobre una página con funciones. Devuelve true si la tecla se consumió.
static bool page_action_key(int32_t key)
{
    if (value_target)
    {
        value_edit_key(key);
        return true;
    }

    const PageAction *actions = nullptr;
    const uint8_t count = page_actions(page, &actions);
    if (count == 0)
        return false;
    if (action_sel >= count)
        action_sel = -1; // las funciones cambiaron (otra etapa)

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
    value_target = nullptr;
    wake();
    mode = UI_DASHBOARD; // mostrar el nuevo estado de inmediato
    if (current == MS_FAULT || current == MS_ESTOP)
    {
        page = DASH_SETTINGS; // el motivo y qué hacer, con Rearmar ya marcada
        action_sel = 0;
    }
    dirty = true;
}

// Muestra la página de un modo que cambió de etapa (salvo con un valor del
// menú a medio editar).
static void bring_page(DashboardPage p)
{
    action_sel = -1;
    if (menu_get_state() == MENU_STATE_EDIT)
        return;
    notice_active = false;
    mode = UI_DASHBOARD;
    page = p;
    wake();
}

static void ui_handle(const Event &evt)
{
    if (evt.type != EVT_KEY_PRESS)
        return;

    buzzer_play(2000, 30, 1);
    wake();
    dirty = true;

    // Una tecla durante el aviso del apagado automático solo lo cancela.
    const bool auto_off_warning = power_auto_off_remaining_ms() <= POWER_WARNING_MS;
    power_note_activity();
    if (auto_off_warning)
        return;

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

    if (mode == UI_WIFI)
    {
        wifi_key(evt.value);
        return;
    }

    // En el dashboard: las funciones de la página; girar cambia de página y
    // la pulsación larga (o pulsar en una página sin funciones) abre el menú.
    if (mode == UI_DASHBOARD)
    {
        if (page_action_key(evt.value))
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

    if (((mode == UI_MENU && menu_get_state() != MENU_STATE_EDIT) || mode == UI_WIFI) &&
        now - last_activity > UI_TIMEOUT_MS)
    {
        mode = UI_DASHBOARD;
        dirty = true;
    }

    // Apagado automático cerca: el aviso tapa la pantalla, a brillo normal.
    const uint32_t auto_off_ms = power_auto_off_remaining_ms();
    const bool auto_off_warning = auto_off_ms <= POWER_WARNING_MS;
    if (auto_off_warning && dimmed)
        wake_display_only();

    if (!dimmed && !auto_off_warning && now - last_activity >= OLED_DIM_MS)
    {
        display_set_dim(true); // solo afecta a la OLED
        dimmed = true;
    }

    if (action_sel >= 0 && (mode != UI_DASHBOARD || now - last_activity > UI_ACTION_MS))
    {
        action_sel = -1;
        dirty = true;
    }

    if (value_target && (mode != UI_DASHBOARD || page != value_target->page || !value_target->allowed() ||
                         now - last_activity > UI_VALUE_EDIT_MS))
    {
        value_target = nullptr;
        dirty = true;
    }

    // Un modo cambió de etapa: mostrar su página con las funciones nuevas.
    const weigh::BulkState bulk_state = bulk_counter().state();
    if (bulk_state != bulk_seen_state)
    {
        bulk_seen_state = bulk_state;
        if (bulk_state != weigh::BulkState::IDLE)
            bring_page(DASH_BULK);
        else
            action_sel = -1;
        dirty = true;
    }
    const CountStage stage = current_count_stage();
    if (stage != count_seen_stage)
    {
        count_seen_stage = stage;
        if (stage != CountStage::NO_SAMPLE)
            bring_page(DASH_COUNT);
        else
            action_sel = -1;
        dirty = true;
    }

    // La pregunta del muestreo exige respuesta: Descartar (lo seguro) queda
    // marcada sin tener que entrar a elegir; un pulso la activa.
    if ((stage == CountStage::QUESTION || stage == CountStage::LOT) && mode == UI_DASHBOARD && page == DASH_COUNT && action_sel < 0)
    {
        action_sel = 0;
        dirty = true;
    }

    // Apagar armada dura lo que dura la elección.
    if (power_armed && (action_sel < 0 || mode != UI_DASHBOARD || page != DASH_POWER))
    {
        power_armed = false;
        dirty = true;
    }

    if (notice_active && now - notice_since >= UI_NOTICE_MS)
    {
        notice_active = false;
        dirty = true;
    }

    if (net_scan_revision() != wifi_seen_revision)
    {
        wifi_seen_revision = net_scan_revision();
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
        dirty = true;
    }

    if (now - last_render >= UI_REFRESH_MS)
        dirty = true;

    if (!dirty || now - last_render < UI_MIN_RENDER_MS)
        return;

    MenuView view = {};
    if (auto_off_warning)
        power_warning_format((auto_off_ms + 999) / 1000, &view);
    else if (notice_active)
        notice_render(&view);
    else if (mode == UI_SPLASH)
        splash_render(&view);
    else if (mode == UI_DASHBOARD && page == DASH_SCALE)
        scale_page_render(&view);
    else if (mode == UI_DASHBOARD && page == DASH_BULK)
        bulk_page_render(&view);
    else if (mode == UI_DASHBOARD && page == DASH_COUNT)
        count_page_render(&view);
    else if (mode == UI_DASHBOARD && page == DASH_POWER)
        power_render(&view);
    else if (mode == UI_WIFI)
        wifi_render(&view);
    else if (mode == UI_DASHBOARD)
        settings_render(&view);
    else
        menu_render(&view);

    display_render(&view);   // el driver solo escribe las líneas que cambian
    dirty = false;
    last_render = now;
}

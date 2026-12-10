#include "menu.h"
#include "menu_table.h"
#include "menu_format.h"
#include <string.h>
#include <stdio.h>
#include "modules/console/console.h"
#include "core/fsm/machine.h"
#include "core/model/key_types.h"
#include "core/model/domain_capabilities.h"
#include "input/command/parser.h"
#include "lib/interface_hmi/accel_input.h"

//*********** FORWARDS ************ */
static DomainType menu_item_get_domain(const MenuItem *item);
static ParamType menu_item_get_param(const MenuItem *item);
static uint8_t menu_item_get_instance(const MenuItem *item);
//****

static AccelTracker acc = {0, 0, 0, 500};

static MenuState state;

static int32_t edit_value;
static uint8_t edit_item_id;

static uint8_t cursor;
static uint8_t scroll;
static uint8_t parent;

static uint8_t parent_stack[MENU_MAX_DEPTH];
static uint8_t level;
static bool exit_requested = false;

static int32_t menu_get_current_value(const MenuItem *item);
static void menu_run_item_command(const MenuItem *item, Token *tokens);
static int menu_item_token_count(const MenuItem *item);
static void menu_commit_edit();
int32_t menu_get_display_value(uint8_t item_id, const MenuItem *item);

static uint8_t child_count(uint8_t parent_id)
{
    uint8_t count = 0;

    for (uint8_t i = 0; i < menu_table_size; i++)
    {
        MenuItem item;
        memcpy_P(&item, &menu_table[i], sizeof(MenuItem));

        if (item.parent == parent_id)
            count++;
    }

    return count;
}

static uint8_t child_at(uint8_t parent_id, uint8_t index)
{
    uint8_t count = 0;

    for (uint8_t i = 0; i < menu_table_size; i++)
    {
        MenuItem item;
        memcpy_P(&item, &menu_table[i], sizeof(MenuItem));

        if (item.parent == parent_id)
        {
            if (count == index)
                return i;

            count++;
        }
    }

    return 0;
}

void menu_init(void)
{
    state = MENU_STATE_NAV;

    cursor = 0;
    scroll = 0;

    parent = 255;

    level = 0;
    exit_requested = false;
}

void menu_open(uint8_t submenu_id)
{
    menu_init();
    parent = submenu_id;
}

bool menu_take_exit(void)
{
    const bool requested = exit_requested;
    exit_requested = false;
    return requested;
}

// Subir un nivel; en el primero, salir del menú.
static void menu_go_back(void)
{
    if (level > 0)
    {
        parent = parent_stack[--level];
        cursor = 0;
        scroll = 0;
    }
    else
    {
        exit_requested = true;
    }
}


void menu_input(MenuInputEvent ev)
{
    uint8_t count = child_count(parent);

    uint8_t index = child_at(parent, cursor);
    MenuItem item;
    memcpy_P(&item, &menu_table[index], sizeof(MenuItem));

    if (state == MENU_STATE_NAV && ev == MENU_ENTER)
    {

        if (item.type == MENU_ITEM_PARAM)
        {
            edit_item_id = index;

            edit_value = menu_get_current_value(&item);

            // Partir de un valor dentro del rango (p. ej. año 2000 si el
            // reloj no está ajustado y el valor leído es 0).
            const DomainCapabilities *caps = get_domain_caps(menu_item_get_domain(&item));
            const ParamType param = menu_item_get_param(&item);
            if (caps && param < PARAM_COUNT && caps->param_ranges[param].has_range)
            {
                const ParamRange &range = caps->param_ranges[param];
                if (edit_value < range.min)
                    edit_value = range.min;
                if (edit_value > range.max)
                    edit_value = range.max;
            }

            state = MENU_STATE_EDIT;

            Console_Print(MSG_DBG, "EDIT %ld", edit_value);
            return;
        }
    }

    if (state == MENU_STATE_EDIT)
    {
        DomainType domain = menu_item_get_domain(&item);
        ParamType param = menu_item_get_param(&item);

        const DomainCapabilities *caps = get_domain_caps(domain);
        if (!caps || param >= PARAM_COUNT)
        {
            Console_Print(MSG_ERR, "Menu item without capabilities");
            state = MENU_STATE_NAV;
            return;
        }
        ParamRange range = caps->param_ranges[param];

        int step = accel_update(&acc, ev, 1, range.max_step);

        switch (ev)
        {
        case MENU_UP:
            edit_value += step;
            if (range.has_range && edit_value > range.max)
                edit_value = range.max;
            break;

        case MENU_DOWN:
            edit_value -= step;
            if (range.has_range && edit_value < range.min)
                edit_value = range.min;
            break;
        case MENU_ENTER:
            menu_commit_edit();
            state = MENU_STATE_NAV;
            break;

        case MENU_BACK:
            state = MENU_STATE_NAV;
            Console_Print(MSG_DBG, "EDIT CANCEL");
            break;
        case MENU_LONG:
            break;
        }

        // Console_Print(MSG_LOG, "VAL=%ld", edit_value);
        return;
    }

    switch (ev)
    {
    case MENU_UP:

        if (cursor > 0)
            cursor--;

        if (cursor < scroll)
            scroll--;

        break;

    case MENU_DOWN:

        if (count > 0 && cursor < count - 1)
            cursor++;

        if (cursor >= scroll + MENU_MAX_VISIBLE)
            scroll++;

        break;

    case MENU_ENTER:
    {
        uint8_t index = child_at(parent, cursor);

        MenuItem item;
        memcpy_P(&item, &menu_table[index], sizeof(MenuItem));

        if (item.type == MENU_ITEM_SUBMENU && level < MENU_MAX_DEPTH)
        {
            parent_stack[level++] = parent;
            parent = item.id;

            cursor = 0;
            scroll = 0;
        }

        else if (item.type == MENU_ITEM_BACK)
        {
            menu_go_back();
        }

        else if (item.type == MENU_ITEM_COMMAND)
        {
            menu_run_item_command(&item, item.tokens);
        }
    }
    break;

    case MENU_BACK:
        menu_go_back();
        break;

    case MENU_LONG:
        exit_requested = true; // pulsación larga: volver al dashboard
        break;

    default:
        break;
    }
}

void menu_render(MenuView *view)
{
    uint8_t count = child_count(parent);

    view->count = 0;
    view->cursor = cursor - scroll;
    view->show_cursor = 1;

    for (uint8_t i = 0; i < MENU_MAX_VISIBLE; i++)
    {
        uint8_t idx = scroll + i;

        if (idx >= count)
            break;

        uint8_t table_index = child_at(parent, idx);

        MenuItem item;
        memcpy_P(&item, &menu_table[table_index], sizeof(MenuItem));

        char label[20];

        strcpy_P(label, (PGM_P)item.label);

        // PARAM: editable. VALUE con comando asociado: solo lectura.
        // (Un VALUE sin comando muestra solo el texto.)
        const bool shows_value =
            item.type == MENU_ITEM_PARAM ||
            (item.type == MENU_ITEM_VALUE && menu_item_token_count(&item) > 0);

        if (shows_value)
        {
            int32_t val = menu_get_display_value(table_index, &item);

            char unit[8] = "";
            if (item.unit != NULL)
                strcpy_P(unit, (PGM_P)item.unit);

            menu_format_value_line(view->lines[i], MENU_LINE_LEN, label, static_cast<long>(val), unit);
        }
        else
        {
            snprintf(view->lines[i], MENU_LINE_LEN, "%s", label);
        }

        view->count++;
    }
}

static void menu_commit_edit()
{
    MenuItem item;

    memcpy_P(&item, &menu_table[edit_item_id], sizeof(MenuItem));

    Token tokens[MENU_ITEM_MAX_TOKENS];

    memcpy(tokens, item.tokens, sizeof(tokens));

    tokens[4].number = edit_value;

    menu_run_item_command(&item, tokens);
}

MenuState menu_get_state()
{
    return state;
}

int32_t menu_get_display_value(uint8_t item_id, const MenuItem *item)
{
    if (state == MENU_STATE_EDIT && item_id == edit_item_id)
    {
        return edit_value;
    }

    return menu_get_current_value(item);
}

//*********** HEPPERS ***********

static DomainType menu_item_get_domain(const MenuItem *item)
{
    return item->tokens[1].domain;
}

static ParamType menu_item_get_param(const MenuItem *item)
{
    return item->tokens[3].param;
}

static uint8_t menu_item_get_instance(const MenuItem *item)
{
    return item->tokens[2].number;
}

// Número de tokens válidos del comando del ítem (los sobrantes son TOKEN_UNKNOWN).
static int menu_item_token_count(const MenuItem *item)
{
    int count = 0;
    while (count < MENU_ITEM_MAX_TOKENS && item->tokens[count].type != TOKEN_UNKNOWN)
        count++;
    return count;
}

static void menu_run_item_command(const MenuItem *item, Token *tokens)
{
    const int count = menu_item_token_count(item);
    if (count == 0)
    {
        Console_Print(MSG_ERR, "Menu item without command");
        return;
    }
    parser_process_tokens(tokens, count, EVT_SRC_UI);
}

// Lee el valor a través del núcleo: el menú no conoce los módulos.
static int32_t menu_get_current_value(const MenuItem *item)
{
    int32_t value = 0;
    machine_get_param(menu_item_get_domain(item),
                      menu_item_get_instance(item),
                      menu_item_get_param(item),
                      &value);
    return value;
}


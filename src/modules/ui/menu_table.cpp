#include "menu_table.h"

#define TOK_CMD(x)                \
    {                             \
        TOKEN_CMD, { .cmd = (x) } \
    }
#define TOK_DOMAIN(x)                   \
    {                                   \
        TOKEN_DOMAIN, { .domain = (x) } \
    }
#define TOK_PARAM(x)                  \
    {                                 \
        TOKEN_PARAM, { .param = (x) } \
    }
#define TOK_NUM(x)                      \
    {                                   \
        TOKEN_NUMBER, { .number = (x) } \
    }
#define NO_UNIT NULL


const char unit_ms[] PROGMEM = "ms";
const char unit_percent[] PROGMEM = "%";

const char label_motor[] PROGMEM = "Motor";
const char label_led[] PROGMEM = "Led State";
const char label_system[] PROGMEM = "System";
const char label_speed[] PROGMEM = "Speed";
const char label_stop[] PROGMEM = "Stop";
const char label_back[] PROGMEM = "< Back";
const char label_reset[] PROGMEM = "Reset";
const char label_led_state1[] PROGMEM = "Estado 1";
const char label_led_state2[] PROGMEM = "Estado 2";
const char label_led_state0[] PROGMEM = "Led OFF";
const char label_led_time[] PROGMEM = "Time";
const char label_led_duty[] PROGMEM = "Duty";
const char label_clock[] PROGMEM = "Clock";
const char label_year[] PROGMEM = "Year";
const char label_month[] PROGMEM = "Month";
const char label_day[] PROGMEM = "Day";
const char label_hour[] PROGMEM = "Hour";
const char label_minute[] PROGMEM = "Minute";
const char label_second[] PROGMEM = "Second";

const MenuItem menu_table[] PROGMEM =
    {
        {0, 255, MENU_ITEM_SUBMENU, label_motor},
        {1, 255, MENU_ITEM_SUBMENU, label_led},
        {2, 255, MENU_ITEM_SUBMENU, label_system},

        {3, 0, MENU_ITEM_VALUE, label_speed},
        {4, 0, MENU_ITEM_COMMAND, label_stop, NO_UNIT, {TOK_CMD(EVT_STOP)}},
        {5, 0, MENU_ITEM_BACK, label_back},

        {6, 2, MENU_ITEM_COMMAND, label_reset, NO_UNIT, {TOK_CMD(EVT_RESET)}},
        {7, 2, MENU_ITEM_BACK, label_back},

        {8, 1, MENU_ITEM_COMMAND, label_led_state1, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_LED), TOK_NUM(0),TOK_PARAM(PARAM_STATE),TOK_NUM(1)}},
        {9, 1, MENU_ITEM_COMMAND, label_led_state2, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_LED), TOK_NUM(0),TOK_PARAM(PARAM_STATE),TOK_NUM(2)}},
        {10, 1, MENU_ITEM_COMMAND, label_led_state0, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_LED), TOK_NUM(0),TOK_PARAM(PARAM_STATE),TOK_NUM(0)}},
        {11, 1, MENU_ITEM_PARAM, label_led_time, unit_ms, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_LED), TOK_NUM(0),TOK_PARAM(PARAM_TIME),TOK_NUM(0)}},
        {13, 1, MENU_ITEM_PARAM, label_led_duty, unit_percent, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_LED), TOK_NUM(0),TOK_PARAM(PARAM_DUTY),TOK_NUM(0)}},
        {12, 1, MENU_ITEM_BACK, label_back},

        // Reloj: cada campo se aplica al confirmar (SET CLOCK 0 <campo> <valor>)
        {14, 255, MENU_ITEM_SUBMENU, label_clock},
        {15, 14, MENU_ITEM_PARAM, label_year, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_CLOCK), TOK_NUM(0), TOK_PARAM(PARAM_YEAR), TOK_NUM(0)}},
        {16, 14, MENU_ITEM_PARAM, label_month, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_CLOCK), TOK_NUM(0), TOK_PARAM(PARAM_MONTH), TOK_NUM(0)}},
        {17, 14, MENU_ITEM_PARAM, label_day, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_CLOCK), TOK_NUM(0), TOK_PARAM(PARAM_DAY), TOK_NUM(0)}},
        {18, 14, MENU_ITEM_PARAM, label_hour, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_CLOCK), TOK_NUM(0), TOK_PARAM(PARAM_HOUR), TOK_NUM(0)}},
        {19, 14, MENU_ITEM_PARAM, label_minute, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_CLOCK), TOK_NUM(0), TOK_PARAM(PARAM_MINUTE), TOK_NUM(0)}},
        {20, 14, MENU_ITEM_PARAM, label_second, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_CLOCK), TOK_NUM(0), TOK_PARAM(PARAM_SECOND), TOK_NUM(0)}},
        {21, 14, MENU_ITEM_BACK, label_back},
};

const uint8_t menu_table_size = sizeof(menu_table) / sizeof(MenuItem);
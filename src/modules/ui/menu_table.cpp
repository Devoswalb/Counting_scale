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
const char label_motor_pos[] PROGMEM = "Pos";
const char label_move_fwd[] PROGMEM = "Move +200";
const char label_move_back[] PROGMEM = "Move -200";
const char label_home[] PROGMEM = "Home";
const char unit_hz[] PROGMEM = "Hz";
const char label_back[] PROGMEM = "< Back";
const char label_reset[] PROGMEM = "Reset";
const char label_led_state1[] PROGMEM = "Estado 1";
const char label_led_state2[] PROGMEM = "Estado 2";
const char label_led_state0[] PROGMEM = "Led OFF";
const char label_led_time[] PROGMEM = "Time";
const char label_led_duty[] PROGMEM = "Duty";
const char label_clock[] PROGMEM = "Clock";
const char label_outputs[] PROGMEM = "Outputs";
const char label_relay_on[] PROGMEM = "Relay1 ON";
const char label_relay_off[] PROGMEM = "Relay1 OFF";
const char label_relay_pulse[] PROGMEM = "Relay1 pulse";
const char label_relay_pulse_ms[] PROGMEM = "Pulse";
const char label_pwm_level[] PROGMEM = "PWM1";
const char label_pwm_off[] PROGMEM = "PWM1 OFF";
const char label_sensors[] PROGMEM = "Sensors";
const char label_limit1[] PROGMEM = "LIMIT1";
const char label_count1[] PROGMEM = "Count1";
const char label_sens2[] PROGMEM = "SENS2";
const char label_pot1[] PROGMEM = "POT1";
const char label_an2[] PROGMEM = "AN2";
const char label_reset_count1[] PROGMEM = "Reset count1";
const char unit_mv[] PROGMEM = "mV";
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

        // Motor: MOTOR 0 (config/motors.h)
        {3, 0, MENU_ITEM_PARAM, label_speed, unit_hz, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_MOTOR), TOK_NUM(0), TOK_PARAM(PARAM_SPEED), TOK_NUM(0)}},
        {37, 0, MENU_ITEM_VALUE, label_motor_pos, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_MOTOR), TOK_NUM(0), TOK_PARAM(PARAM_POS), TOK_NUM(0)}},
        {38, 0, MENU_ITEM_COMMAND, label_move_fwd, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_MOTOR), TOK_NUM(0), TOK_PARAM(PARAM_MOVE), TOK_NUM(200)}},
        {39, 0, MENU_ITEM_COMMAND, label_move_back, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_MOTOR), TOK_NUM(0), TOK_PARAM(PARAM_MOVE), TOK_NUM(-200)}},
        {40, 0, MENU_ITEM_COMMAND, label_home, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_MOTOR), TOK_NUM(0), TOK_PARAM(PARAM_HOME), TOK_NUM(-1)}},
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

        // Actuadores (OUT 0 = RELAY1, OUT 1 = PWM1 en config/actuators.h)
        {22, 255, MENU_ITEM_SUBMENU, label_outputs},
        {23, 22, MENU_ITEM_COMMAND, label_relay_on, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_OUTPUT), TOK_NUM(0), TOK_PARAM(PARAM_STATE), TOK_NUM(1)}},
        {24, 22, MENU_ITEM_COMMAND, label_relay_off, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_OUTPUT), TOK_NUM(0), TOK_PARAM(PARAM_STATE), TOK_NUM(0)}},
        {25, 22, MENU_ITEM_COMMAND, label_relay_pulse, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_OUTPUT), TOK_NUM(0), TOK_PARAM(PARAM_PULSE), TOK_NUM(500)}},
        {26, 22, MENU_ITEM_PARAM, label_pwm_level, unit_percent, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_OUTPUT), TOK_NUM(1), TOK_PARAM(PARAM_DUTY), TOK_NUM(0)}},
        {27, 22, MENU_ITEM_COMMAND, label_pwm_off, NO_UNIT, {TOK_CMD(EVT_STOP), TOK_DOMAIN(DOMAIN_OUTPUT), TOK_NUM(1)}},
        {28, 22, MENU_ITEM_BACK, label_back},

        // Sensores (config/sensors.h): valores en vivo, solo lectura
        {29, 255, MENU_ITEM_SUBMENU, label_sensors},
        {30, 29, MENU_ITEM_VALUE, label_limit1, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(0), TOK_PARAM(PARAM_STATE), TOK_NUM(0)}},
        {31, 29, MENU_ITEM_VALUE, label_count1, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(0), TOK_PARAM(PARAM_COUNTER), TOK_NUM(0)}},
        {32, 29, MENU_ITEM_VALUE, label_sens2, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(1), TOK_PARAM(PARAM_STATE), TOK_NUM(0)}},
        {33, 29, MENU_ITEM_VALUE, label_pot1, unit_percent, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(2), TOK_PARAM(PARAM_VALUE), TOK_NUM(0)}},
        {34, 29, MENU_ITEM_VALUE, label_an2, unit_mv, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(3), TOK_PARAM(PARAM_VALUE), TOK_NUM(0)}},
        {35, 29, MENU_ITEM_COMMAND, label_reset_count1, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(0), TOK_PARAM(PARAM_COUNTER), TOK_NUM(0)}},
        {36, 29, MENU_ITEM_BACK, label_back},
};

const uint8_t menu_table_size = sizeof(menu_table) / sizeof(MenuItem);
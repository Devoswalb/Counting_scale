#include "menu_table.h"
#include "config/actuators.h"
#include "config/motors.h"
#include "config/sensors.h"
#include "config/machine_config.h"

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
const char label_motor0[] PROGMEM = "Motor 0";
const char label_motor1[] PROGMEM = "Motor 1";
const char label_accel[] PROGMEM = "Accel";
const char label_stop_all[] PROGMEM = "Stop all";
const char label_relay_time[] PROGMEM = "R1 time";
const char label_relay_duty[] PROGMEM = "R1 duty";
const char label_relay_blink_on[] PROGMEM = "R1 blink ON";
const char label_relay_blink_off[] PROGMEM = "R1 blink OFF";
const char label_pwm_on[] PROGMEM = "PWM1 ON";
const char label_home1[] PROGMEM = "HOME1";
const char label_home2[] PROGMEM = "HOME2";
const char label_recipes[] PROGMEM = "Recipes";
const char label_recipe0[] PROGMEM = "Start recipe 0";
const char label_recipe1[] PROGMEM = "Start recipe 1";
const char label_recipe2[] PROGMEM = "Start recipe 2";
const char label_recipe3[] PROGMEM = "Start recipe 3";
const char label_counters[] PROGMEM = "Counters";
const char label_counter0[] PROGMEM = "Counter 0";
const char label_counter1[] PROGMEM = "Counter 1";
const char label_counter2[] PROGMEM = "Counter 2";
const char label_counter3[] PROGMEM = "Counter 3";
const char label_count[] PROGMEM = "Count";
const char label_input[] PROGMEM = "Input";
const char label_clear[] PROGMEM = "Clear";
const char label_resume[] PROGMEM = "Resume";
const char label_pause[] PROGMEM = "Pause";

// La tabla nombra instancias por número: comprobar que existen.
static_assert(MOTOR_COUNT == 2, "menu_table: el menú Motor tiene un submenú por motor (Motor 0 y Motor 1)");
static_assert(ACTUATOR_COUNT >= 2, "menu_table: Outputs usa OUT 0 (RELAY1) y OUT 1 (PWM1)");
static_assert(CONFIG_RECIPE_COUNT == 4, "menu_table: Recipes tiene un elemento por receta");
static_assert(CONFIG_COUNTER_COUNT == 4, "menu_table: Counters tiene un submenú por contador");
static_assert(SENSOR_COUNT > SENSOR_ID_HOME2, "menu_table: Sensors muestra los sensores 0..3, HOME1 y HOME2");

// Submenú de un motor: los mismos ítems, cambia la instancia `n`.
// Usa los ids first_id .. first_id + 7.
#define MOTOR_MENU(menu_id, first_id, n)                                                                                                                      \
    {(first_id) + 0, menu_id, MENU_ITEM_PARAM, label_speed, unit_hz, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_MOTOR), TOK_NUM(n), TOK_PARAM(PARAM_SPEED), TOK_NUM(0)}}, \
    {(first_id) + 1, menu_id, MENU_ITEM_PARAM, label_accel, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_MOTOR), TOK_NUM(n), TOK_PARAM(PARAM_ACCEL), TOK_NUM(0)}}, \
    {(first_id) + 2, menu_id, MENU_ITEM_VALUE, label_motor_pos, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_MOTOR), TOK_NUM(n), TOK_PARAM(PARAM_POS), TOK_NUM(0)}}, \
    {(first_id) + 3, menu_id, MENU_ITEM_COMMAND, label_move_fwd, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_MOTOR), TOK_NUM(n), TOK_PARAM(PARAM_MOVE), TOK_NUM(200)}}, \
    {(first_id) + 4, menu_id, MENU_ITEM_COMMAND, label_move_back, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_MOTOR), TOK_NUM(n), TOK_PARAM(PARAM_MOVE), TOK_NUM(-200)}}, \
    {(first_id) + 5, menu_id, MENU_ITEM_COMMAND, label_home, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_MOTOR), TOK_NUM(n), TOK_PARAM(PARAM_HOME), TOK_NUM(-1)}}, \
    {(first_id) + 6, menu_id, MENU_ITEM_COMMAND, label_stop, NO_UNIT, {TOK_CMD(EVT_STOP), TOK_DOMAIN(DOMAIN_MOTOR), TOK_NUM(n)}}, \
    {(first_id) + 7, menu_id, MENU_ITEM_BACK, label_back}

// Submenú de un contador: cuenta en vivo, entrada (sensor, -1 = ninguna),
// borrar, reanudar y pausar. Usa los ids first_id .. first_id + 5.
#define COUNTER_MENU(menu_id, first_id, n)                                                                                                                      \
    {(first_id) + 0, menu_id, MENU_ITEM_VALUE, label_count, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_COUNTER), TOK_NUM(n), TOK_PARAM(PARAM_VALUE), TOK_NUM(0)}}, \
    {(first_id) + 1, menu_id, MENU_ITEM_PARAM, label_input, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_COUNTER), TOK_NUM(n), TOK_PARAM(PARAM_INPUT), TOK_NUM(0)}}, \
    {(first_id) + 2, menu_id, MENU_ITEM_COMMAND, label_clear, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_COUNTER), TOK_NUM(n), TOK_PARAM(PARAM_VALUE), TOK_NUM(0)}}, \
    {(first_id) + 3, menu_id, MENU_ITEM_COMMAND, label_resume, NO_UNIT, {TOK_CMD(EVT_START), TOK_DOMAIN(DOMAIN_COUNTER), TOK_NUM(n)}}, \
    {(first_id) + 4, menu_id, MENU_ITEM_COMMAND, label_pause, NO_UNIT, {TOK_CMD(EVT_STOP), TOK_DOMAIN(DOMAIN_COUNTER), TOK_NUM(n)}}, \
    {(first_id) + 5, menu_id, MENU_ITEM_BACK, label_back}

// id: único en la tabla. parent: id del submenú que lo contiene (255 = raíz).
// Los ids no tienen que ser consecutivos; el orden de las filas es el del menú.
const MenuItem menu_table[] PROGMEM =
    {
        {0, 255, MENU_ITEM_SUBMENU, label_motor},
        {2, 255, MENU_ITEM_SUBMENU, label_system},

        // Motores (config/motors.h): un submenú por motor
        {41, 0, MENU_ITEM_SUBMENU, label_motor0},
        {42, 0, MENU_ITEM_SUBMENU, label_motor1},
        {5, 0, MENU_ITEM_BACK, label_back},
        MOTOR_MENU(41, 60, 0),
        MOTOR_MENU(42, 70, 1),

        // Sistema: parar todo (STOP global) y rearmar tras FAULT / E-STOP
        {4, 2, MENU_ITEM_COMMAND, label_stop_all, NO_UNIT, {TOK_CMD(EVT_STOP)}},
        {6, 2, MENU_ITEM_COMMAND, label_reset, NO_UNIT, {TOK_CMD(EVT_RESET)}},
        {7, 2, MENU_ITEM_BACK, label_back},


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
        // Parpadeo del relé: periodo y % encendido, se aplican con "R1 blink ON"
        {43, 22, MENU_ITEM_PARAM, label_relay_time, unit_ms, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_OUTPUT), TOK_NUM(0), TOK_PARAM(PARAM_TIME), TOK_NUM(0)}},
        {44, 22, MENU_ITEM_PARAM, label_relay_duty, unit_percent, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_OUTPUT), TOK_NUM(0), TOK_PARAM(PARAM_DUTY), TOK_NUM(0)}},
        {45, 22, MENU_ITEM_COMMAND, label_relay_blink_on, NO_UNIT, {TOK_CMD(EVT_START), TOK_DOMAIN(DOMAIN_OUTPUT), TOK_NUM(0)}},
        {46, 22, MENU_ITEM_COMMAND, label_relay_blink_off, NO_UNIT, {TOK_CMD(EVT_STOP), TOK_DOMAIN(DOMAIN_OUTPUT), TOK_NUM(0)}},
        {26, 22, MENU_ITEM_PARAM, label_pwm_level, unit_percent, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_OUTPUT), TOK_NUM(1), TOK_PARAM(PARAM_DUTY), TOK_NUM(0)}},
        {47, 22, MENU_ITEM_COMMAND, label_pwm_on, NO_UNIT, {TOK_CMD(EVT_START), TOK_DOMAIN(DOMAIN_OUTPUT), TOK_NUM(1)}},
        {27, 22, MENU_ITEM_COMMAND, label_pwm_off, NO_UNIT, {TOK_CMD(EVT_STOP), TOK_DOMAIN(DOMAIN_OUTPUT), TOK_NUM(1)}},
        {28, 22, MENU_ITEM_BACK, label_back},

        // Sensores (config/sensors.h): valores en vivo, solo lectura
        {29, 255, MENU_ITEM_SUBMENU, label_sensors},
        {30, 29, MENU_ITEM_VALUE, label_limit1, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(0), TOK_PARAM(PARAM_STATE), TOK_NUM(0)}},
        {31, 29, MENU_ITEM_VALUE, label_count1, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(0), TOK_PARAM(PARAM_COUNTER), TOK_NUM(0)}},
        {32, 29, MENU_ITEM_VALUE, label_sens2, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(1), TOK_PARAM(PARAM_STATE), TOK_NUM(0)}},
        {33, 29, MENU_ITEM_VALUE, label_pot1, unit_percent, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(2), TOK_PARAM(PARAM_VALUE), TOK_NUM(0)}},
        {34, 29, MENU_ITEM_VALUE, label_an2, unit_mv, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(3), TOK_PARAM(PARAM_VALUE), TOK_NUM(0)}},
        {48, 29, MENU_ITEM_VALUE, label_home1, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(SENSOR_ID_HOME1), TOK_PARAM(PARAM_STATE), TOK_NUM(0)}},
        {49, 29, MENU_ITEM_VALUE, label_home2, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(SENSOR_ID_HOME2), TOK_PARAM(PARAM_STATE), TOK_NUM(0)}},
        {35, 29, MENU_ITEM_COMMAND, label_reset_count1, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(0), TOK_PARAM(PARAM_COUNTER), TOK_NUM(0)}},
        {36, 29, MENU_ITEM_BACK, label_back},

        // Recetas: se editan por consola; aquí solo se arrancan y se paran
        {50, 255, MENU_ITEM_SUBMENU, label_recipes},
        {51, 50, MENU_ITEM_COMMAND, label_recipe0, NO_UNIT, {TOK_CMD(EVT_START), TOK_DOMAIN(DOMAIN_RECIPE), TOK_NUM(0)}},
        {52, 50, MENU_ITEM_COMMAND, label_recipe1, NO_UNIT, {TOK_CMD(EVT_START), TOK_DOMAIN(DOMAIN_RECIPE), TOK_NUM(1)}},
        {53, 50, MENU_ITEM_COMMAND, label_recipe2, NO_UNIT, {TOK_CMD(EVT_START), TOK_DOMAIN(DOMAIN_RECIPE), TOK_NUM(2)}},
        {54, 50, MENU_ITEM_COMMAND, label_recipe3, NO_UNIT, {TOK_CMD(EVT_START), TOK_DOMAIN(DOMAIN_RECIPE), TOK_NUM(3)}},
        {55, 50, MENU_ITEM_COMMAND, label_stop_all, NO_UNIT, {TOK_CMD(EVT_STOP)}},
        {56, 50, MENU_ITEM_BACK, label_back},

        // Contadores (no se guardan; la entrada asignada sí, con SAVE COUNTER)
        {80, 255, MENU_ITEM_SUBMENU, label_counters},
        {81, 80, MENU_ITEM_SUBMENU, label_counter0},
        {82, 80, MENU_ITEM_SUBMENU, label_counter1},
        {83, 80, MENU_ITEM_SUBMENU, label_counter2},
        {84, 80, MENU_ITEM_SUBMENU, label_counter3},
        {85, 80, MENU_ITEM_BACK, label_back},
        COUNTER_MENU(81, 90, 0),
        COUNTER_MENU(82, 100, 1),
        COUNTER_MENU(83, 110, 2),
        COUNTER_MENU(84, 120, 3),
};

const uint8_t menu_table_size = sizeof(menu_table) / sizeof(MenuItem);
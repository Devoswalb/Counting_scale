#include "menu_table.h"
#include "config/actuators.h"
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

const char label_settings[] PROGMEM = "Ajustes";
const char label_equipment[] PROGMEM = "Equipo";
const char label_sleep[] PROGMEM = "Sleep";
const char label_auto_off[] PROGMEM = "Apagar tras";
const char unit_min[] PROGMEM = "min";
const char label_wifi[] PROGMEM = "WiFi";
const char label_wifi_on[] PROGMEM = "Encender";
const char label_wifi_off[] PROGMEM = "Apagar";
const char label_io[] PROGMEM = "E/S";
const char label_back[] PROGMEM = "< Back";
const char label_rearm[] PROGMEM = "Rearmar";
const char label_clock[] PROGMEM = "Reloj";
const char label_outputs[] PROGMEM = "Salidas";
const char label_relay_on[] PROGMEM = "Relay1 ON";
const char label_relay_off[] PROGMEM = "Relay1 OFF";
const char label_relay_pulse[] PROGMEM = "Relay1 pulse";
const char label_relay_pulse_ms[] PROGMEM = "Pulse";
const char label_pwm_level[] PROGMEM = "PWM1";
const char label_pwm_off[] PROGMEM = "PWM1 OFF";
const char label_sensors[] PROGMEM = "Sensores";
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
const char label_stop_all[] PROGMEM = "Parar todo";
const char label_relay_time[] PROGMEM = "R1 time";
const char label_relay_duty[] PROGMEM = "R1 duty";
const char label_relay_blink_on[] PROGMEM = "R1 blink ON";
const char label_relay_blink_off[] PROGMEM = "R1 blink OFF";
const char label_pwm_on[] PROGMEM = "PWM1 ON";
const char label_recipes[] PROGMEM = "Recetas";
const char label_recipe0[] PROGMEM = "Start recipe 0";
const char label_recipe1[] PROGMEM = "Start recipe 1";
const char label_recipe2[] PROGMEM = "Start recipe 2";
const char label_recipe3[] PROGMEM = "Start recipe 3";
const char label_counters[] PROGMEM = "Contadores";
const char label_counter0[] PROGMEM = "Counter 0";
const char label_counter1[] PROGMEM = "Counter 1";
const char label_counter2[] PROGMEM = "Counter 2";
const char label_counter3[] PROGMEM = "Counter 3";
const char label_count[] PROGMEM = "Count";
const char label_input[] PROGMEM = "Input";
const char label_clear[] PROGMEM = "Clear";
const char label_resume[] PROGMEM = "Resume";
const char label_pause[] PROGMEM = "Pause";
const char label_target[] PROGMEM = "Objetivo";
const char label_tare[] PROGMEM = "Tarar";
const char label_weight[] PROGMEM = "Peso";
const char label_risk_short[] PROGMEM = "R. corto";
const char label_risk_over[] PROGMEM = "R. regalo";
const char label_bag_sd[] PROGMEM = "Var. bolsa";
const char label_save_settings[] PROGMEM = "Guardar ajustes";
const char unit_ppm[] PROGMEM = "ppm";
const char unit_cg[] PROGMEM = "cg";
const char unit_mg[] PROGMEM = "mg";
const char unit_g[] PROGMEM = "g";
const char label_piece_lo[] PROGMEM = "Pieza min";
const char label_piece_hi[] PROGMEM = "Pieza max";
const char label_double_hi[] PROGMEM = "Doble max";
const char label_scale[] PROGMEM = "Balanza";
const char label_calibrate[] PROGMEM = "Calibrar";
const char label_raw[] PROGMEM = "ADC";
const char label_save_cal[] PROGMEM = "Guardar calibr.";
const char label_packing[] PROGMEM = "Conteo";
const char label_verify[] PROGMEM = "Verificar 1 de";
const char label_vboost[] PROGMEM = "Tras fallo 1 de";
const char label_vspan[] PROGMEM = "Refuerzo paq.";
const char label_bulk[] PROGMEM = "Granel";
const char label_bulk_start[] PROGMEM = "Iniciar granel";
const char label_bulk_stop[] PROGMEM = "Terminar granel";
const char label_tray_tare[] PROGMEM = "Tarar bandeja";
const char label_quantity[] PROGMEM = "Cantidad";
const char label_sample_pcs[] PROGMEM = "Muestra pz";
const char label_cv[] PROGMEM = "CV supuesto";
const char label_noise[] PROGMEM = "Ruido balanza";
const char unit_tenth_pct[] PROGMEM = "x0.1%";

// La tabla nombra instancias por número: comprobar que existen.
static_assert(ACTUATOR_COUNT >= 2, "menu_table: Outputs usa OUT 0 (RELAY1) y OUT 1 (PWM1)");
static_assert(CONFIG_RECIPE_COUNT == 4, "menu_table: Recipes tiene un elemento por receta");
static_assert(CONFIG_COUNTER_COUNT == 4, "menu_table: Counters tiene un submenú por contador");
static_assert(SENSOR_COUNT >= 4, "menu_table: Sensors muestra los sensores 0..3");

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
        // Primera opción: rearmar tras FAULT / E-STOP sin pasar por la consola.
        {1, 255, MENU_ITEM_COMMAND, label_rearm, NO_UNIT, {TOK_CMD(EVT_RESET)}},

        // Balanza (domains/domain_scale.h): ids 150..159. Calibrar: tarar en
        // vacío, poner la masa conocida y elegir sus gramos.
        {MENU_ID_SCALE, 255, MENU_ITEM_SUBMENU, label_scale},
        {151, 150, MENU_ITEM_VALUE, label_weight, unit_mg, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SCALE), TOK_NUM(0), TOK_PARAM(PARAM_VALUE), TOK_NUM(0)}},
        {152, 150, MENU_ITEM_COMMAND, label_tare, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_SCALE), TOK_NUM(0), TOK_PARAM(PARAM_TARE), TOK_NUM(1)}},
        {153, 150, MENU_ITEM_PARAM, label_calibrate, unit_g, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_SCALE), TOK_NUM(0), TOK_PARAM(PARAM_CAL), TOK_NUM(0)}},
        {154, 150, MENU_ITEM_COMMAND, label_save_cal, NO_UNIT, {TOK_CMD(EVT_SAVE), TOK_DOMAIN(DOMAIN_SCALE), TOK_NUM(0)}},
        {155, 150, MENU_ITEM_VALUE, label_raw, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SCALE), TOK_NUM(0), TOK_PARAM(PARAM_RAW), TOK_NUM(0)}},
        {156, 150, MENU_ITEM_BACK, label_back},

        // Conteo a granel (domains/domain_bulk.h): ids 170..180
        {MENU_ID_BULK, 255, MENU_ITEM_SUBMENU, label_bulk},
        {171, 170, MENU_ITEM_COMMAND, label_bulk_start, NO_UNIT, {TOK_CMD(EVT_START), TOK_DOMAIN(DOMAIN_BULK), TOK_NUM(0)}},
        {172, 170, MENU_ITEM_COMMAND, label_tray_tare, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_BULK), TOK_NUM(0), TOK_PARAM(PARAM_TARE), TOK_NUM(1)}},
        {173, 170, MENU_ITEM_COMMAND, label_bulk_stop, NO_UNIT, {TOK_CMD(EVT_STOP), TOK_DOMAIN(DOMAIN_BULK), TOK_NUM(0)}},
        {174, 170, MENU_ITEM_VALUE, label_quantity, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_BULK), TOK_NUM(0), TOK_PARAM(PARAM_VALUE), TOK_NUM(0)}},
        {175, 170, MENU_ITEM_PARAM, label_sample_pcs, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_BULK), TOK_NUM(0), TOK_PARAM(PARAM_PIECES), TOK_NUM(0)}},
        {176, 170, MENU_ITEM_PARAM, label_target, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_BULK), TOK_NUM(0), TOK_PARAM(PARAM_TARGET), TOK_NUM(0)}},
        {177, 170, MENU_ITEM_PARAM, label_cv, unit_tenth_pct, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_BULK), TOK_NUM(0), TOK_PARAM(PARAM_CV), TOK_NUM(0)}},
        {178, 170, MENU_ITEM_PARAM, label_noise, unit_mg, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_BULK), TOK_NUM(0), TOK_PARAM(PARAM_NOISE), TOK_NUM(0)}},
        {179, 170, MENU_ITEM_COMMAND, label_save_settings, NO_UNIT, {TOK_CMD(EVT_SAVE), TOK_DOMAIN(DOMAIN_BULK), TOK_NUM(0)}},
        {180, 170, MENU_ITEM_BACK, label_back},

        // Conteo (página CONTEO del dashboard: muestreo y conteo de paquetes).
        // Solo ajustes: empezar, terminar y responder se hace desde la página.
        // Objetivo, riesgos y márgenes son del muestreo (domains/domain_sample.h);
        // la verificación, del conteo de paquetes (domains/domain_pack.h).
        // SAVE guarda todas las secciones cambiadas, también la del conteo.
        {MENU_ID_COUNT, 255, MENU_ITEM_SUBMENU, label_packing},
        {133, MENU_ID_COUNT, MENU_ITEM_PARAM, label_target, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_SAMPLE), TOK_NUM(0), TOK_PARAM(PARAM_TARGET), TOK_NUM(0)}},
        {137, MENU_ID_COUNT, MENU_ITEM_PARAM, label_risk_short, unit_ppm, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_SAMPLE), TOK_NUM(0), TOK_PARAM(PARAM_RSHORT), TOK_NUM(0)}},
        {138, MENU_ID_COUNT, MENU_ITEM_PARAM, label_risk_over, unit_ppm, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_SAMPLE), TOK_NUM(0), TOK_PARAM(PARAM_ROVER), TOK_NUM(0)}},
        {139, MENU_ID_COUNT, MENU_ITEM_PARAM, label_bag_sd, unit_cg, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_SAMPLE), TOK_NUM(0), TOK_PARAM(PARAM_BAGSD), TOK_NUM(0)}},
        {165, MENU_ID_COUNT, MENU_ITEM_PARAM, label_verify, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_PACK), TOK_NUM(0), TOK_PARAM(PARAM_VERIFY), TOK_NUM(0)}},
        {166, MENU_ID_COUNT, MENU_ITEM_PARAM, label_vboost, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_PACK), TOK_NUM(0), TOK_PARAM(PARAM_VBOOST), TOK_NUM(0)}},
        {167, MENU_ID_COUNT, MENU_ITEM_PARAM, label_vspan, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_PACK), TOK_NUM(0), TOK_PARAM(PARAM_VSPAN), TOK_NUM(0)}},
        {142, MENU_ID_COUNT, MENU_ITEM_PARAM, label_piece_lo, unit_percent, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_SAMPLE), TOK_NUM(0), TOK_PARAM(PARAM_LOW), TOK_NUM(0)}},
        {143, MENU_ID_COUNT, MENU_ITEM_PARAM, label_piece_hi, unit_percent, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_SAMPLE), TOK_NUM(0), TOK_PARAM(PARAM_HIGH), TOK_NUM(0)}},
        {144, MENU_ID_COUNT, MENU_ITEM_PARAM, label_double_hi, unit_percent, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_SAMPLE), TOK_NUM(0), TOK_PARAM(PARAM_DOUBLE), TOK_NUM(0)}},
        {140, MENU_ID_COUNT, MENU_ITEM_COMMAND, label_save_settings, NO_UNIT, {TOK_CMD(EVT_SAVE), TOK_DOMAIN(DOMAIN_SAMPLE), TOK_NUM(0)}},
        {141, MENU_ID_COUNT, MENU_ITEM_BACK, label_back},

        // Ajustes generales (página AJUSTES): Reloj, Sleep, WiFi y Equipo.
        {MENU_ID_SETTINGS, 255, MENU_ITEM_SUBMENU, label_settings},
        {MENU_ID_CLOCK, MENU_ID_SETTINGS, MENU_ITEM_SUBMENU, label_clock},
        {MENU_ID_SLEEP, MENU_ID_SETTINGS, MENU_ITEM_SUBMENU, label_sleep},
        {MENU_ID_WIFI, MENU_ID_SETTINGS, MENU_ITEM_SUBMENU, label_wifi},
        {MENU_ID_EQUIPMENT, MENU_ID_SETTINGS, MENU_ITEM_SUBMENU, label_equipment},
        {8, MENU_ID_SETTINGS, MENU_ITEM_BACK, label_back},

        // Sleep: apagado automático en minutos sin uso (0 = no; se guarda al
        // momento). La función Sleep de la página lo abre ya editando.
        {10, MENU_ID_SLEEP, MENU_ITEM_PARAM, label_auto_off, unit_min, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_POWER), TOK_NUM(0), TOK_PARAM(PARAM_TIME), TOK_NUM(0)}},
        {12, MENU_ID_SLEEP, MENU_ITEM_BACK, label_back},

        // WiFi: encender (conecta con la mejor red conocida) o apagar la
        // radio. Queda guardado: así arranca la próxima vez.
        {15, MENU_ID_WIFI, MENU_ITEM_COMMAND, label_wifi_on, NO_UNIT, {TOK_CMD(EVT_START), TOK_DOMAIN(DOMAIN_WIFI), TOK_NUM(0)}},
        {23, MENU_ID_WIFI, MENU_ITEM_COMMAND, label_wifi_off, NO_UNIT, {TOK_CMD(EVT_STOP), TOK_DOMAIN(DOMAIN_WIFI), TOK_NUM(0)}},
        {30, MENU_ID_WIFI, MENU_ITEM_BACK, label_back},

        // Equipo: parar todo (STOP global), rearmar tras FAULT / E-STOP y E/S
        {4, MENU_ID_EQUIPMENT, MENU_ITEM_COMMAND, label_stop_all, NO_UNIT, {TOK_CMD(EVT_STOP)}},
        {6, MENU_ID_EQUIPMENT, MENU_ITEM_COMMAND, label_rearm, NO_UNIT, {TOK_CMD(EVT_RESET)}},
        {MENU_ID_IO, MENU_ID_EQUIPMENT, MENU_ITEM_SUBMENU, label_io},
        {7, MENU_ID_EQUIPMENT, MENU_ITEM_BACK, label_back},

        // E/S: diagnóstico de salidas y sensores; recetas y contadores
        {22, MENU_ID_IO, MENU_ITEM_SUBMENU, label_outputs},
        {29, MENU_ID_IO, MENU_ITEM_SUBMENU, label_sensors},
        {50, MENU_ID_IO, MENU_ITEM_SUBMENU, label_recipes},
        {80, MENU_ID_IO, MENU_ITEM_SUBMENU, label_counters},
        {9, MENU_ID_IO, MENU_ITEM_BACK, label_back},


        // Reloj: cada campo se aplica al confirmar (SET CLOCK 0 <campo> <valor>)
                {15, 14, MENU_ITEM_PARAM, label_year, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_CLOCK), TOK_NUM(0), TOK_PARAM(PARAM_YEAR), TOK_NUM(0)}},
        {16, 14, MENU_ITEM_PARAM, label_month, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_CLOCK), TOK_NUM(0), TOK_PARAM(PARAM_MONTH), TOK_NUM(0)}},
        {17, 14, MENU_ITEM_PARAM, label_day, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_CLOCK), TOK_NUM(0), TOK_PARAM(PARAM_DAY), TOK_NUM(0)}},
        {18, 14, MENU_ITEM_PARAM, label_hour, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_CLOCK), TOK_NUM(0), TOK_PARAM(PARAM_HOUR), TOK_NUM(0)}},
        {19, 14, MENU_ITEM_PARAM, label_minute, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_CLOCK), TOK_NUM(0), TOK_PARAM(PARAM_MINUTE), TOK_NUM(0)}},
        {20, 14, MENU_ITEM_PARAM, label_second, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_CLOCK), TOK_NUM(0), TOK_PARAM(PARAM_SECOND), TOK_NUM(0)}},
        {21, 14, MENU_ITEM_BACK, label_back},

        // Actuadores (OUT 0 = RELAY1, OUT 1 = PWM1 en config/actuators.h)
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
                {30, 29, MENU_ITEM_VALUE, label_limit1, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(0), TOK_PARAM(PARAM_STATE), TOK_NUM(0)}},
        {31, 29, MENU_ITEM_VALUE, label_count1, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(0), TOK_PARAM(PARAM_COUNTER), TOK_NUM(0)}},
        {32, 29, MENU_ITEM_VALUE, label_sens2, NO_UNIT, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(1), TOK_PARAM(PARAM_STATE), TOK_NUM(0)}},
        {33, 29, MENU_ITEM_VALUE, label_pot1, unit_percent, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(2), TOK_PARAM(PARAM_VALUE), TOK_NUM(0)}},
        {34, 29, MENU_ITEM_VALUE, label_an2, unit_mv, {TOK_CMD(EVT_GET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(3), TOK_PARAM(PARAM_VALUE), TOK_NUM(0)}},
        {35, 29, MENU_ITEM_COMMAND, label_reset_count1, NO_UNIT, {TOK_CMD(EVT_SET), TOK_DOMAIN(DOMAIN_SENSOR), TOK_NUM(0), TOK_PARAM(PARAM_COUNTER), TOK_NUM(0)}},
        {36, 29, MENU_ITEM_BACK, label_back},

        // Recetas: se editan por consola; aquí solo se arrancan y se paran
                {51, 50, MENU_ITEM_COMMAND, label_recipe0, NO_UNIT, {TOK_CMD(EVT_START), TOK_DOMAIN(DOMAIN_RECIPE), TOK_NUM(0)}},
        {52, 50, MENU_ITEM_COMMAND, label_recipe1, NO_UNIT, {TOK_CMD(EVT_START), TOK_DOMAIN(DOMAIN_RECIPE), TOK_NUM(1)}},
        {53, 50, MENU_ITEM_COMMAND, label_recipe2, NO_UNIT, {TOK_CMD(EVT_START), TOK_DOMAIN(DOMAIN_RECIPE), TOK_NUM(2)}},
        {54, 50, MENU_ITEM_COMMAND, label_recipe3, NO_UNIT, {TOK_CMD(EVT_START), TOK_DOMAIN(DOMAIN_RECIPE), TOK_NUM(3)}},
        {55, 50, MENU_ITEM_COMMAND, label_stop_all, NO_UNIT, {TOK_CMD(EVT_STOP)}},
        {56, 50, MENU_ITEM_BACK, label_back},

        // Contadores (no se guardan; la entrada asignada sí, con SAVE COUNTER)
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
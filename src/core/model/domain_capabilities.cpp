#include <stddef.h>

#include "domain_capabilities.h"
#include "core/model/bitmask.h"
#include "config/machine_config.h"
#include "lib/datetime/datetime.h"
#include "config/actuators.h"
#include "modules/output/output.h"
#include "config/sensors.h"
#include "modules/sensor/sensor.h"
#include "modules/ui/splash.h"
#include "config/machine_config.h"
#include "modules/console/console.h"
#include "core/model/event_types.h"
#include "modules/console/console.h"
#include "core/model/domain_types.h"
#include "core/model/event_types.h"
#include "core/model/names.h"

#define PARAM_UNUSED {0,0, 0, false}
#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))

static const DomainCapabilities domain_table[] =
    {
        // DOMMAIN SENSOR ***
        {.domain = DOMAIN_SENSOR,
         .supported_params_mask =
             BIT64(PARAM_STATE) |
             BIT64(PARAM_VALUE) |
             BIT64(PARAM_COUNTER) |
             BIT64(PARAM_LOW) |
             BIT64(PARAM_HIGH),
         .supported_cmds_mask =
             BIT32(EVT_GET) |
             BIT32(EVT_SET) |
             BIT32(EVT_START) |
             BIT32(EVT_STOP) |
             BIT32(EVT_SAVE),
         .param_ranges = {
             [PARAM_UNKNOW] = PARAM_UNUSED,
             [PARAM_STATE] = {.min = 0, .max = 1, .max_step = 0, .has_range = true},
             [PARAM_SPEED] = PARAM_UNUSED,
             [PARAM_DUTY] = PARAM_UNUSED,
             [PARAM_TIME] = PARAM_UNUSED,
             [PARAM_YEAR] = PARAM_UNUSED,
             [PARAM_MONTH] = PARAM_UNUSED,
             [PARAM_DAY] = PARAM_UNUSED,
             [PARAM_HOUR] = PARAM_UNUSED,
             [PARAM_MINUTE] = PARAM_UNUSED,
             [PARAM_SECOND] = PARAM_UNUSED,
             [PARAM_PULSE] = PARAM_UNUSED,
             [PARAM_VALUE] = {.min = -SENSOR_LIMIT, .max = SENSOR_LIMIT, .max_step = 0, .has_range = true},
             [PARAM_COUNTER] = {.min = 0, .max = SENSOR_LIMIT, .max_step = 0, .has_range = true},
             [PARAM_LOW] = {.min = -SENSOR_LIMIT, .max = SENSOR_LIMIT, .max_step = 10, .has_range = true},
             [PARAM_HIGH] = {.min = -SENSOR_LIMIT, .max = SENSOR_LIMIT, .max_step = 10, .has_range = true}},
         .id_range = {.min = 0, .max = SENSOR_COUNT - 1, .has_range = true}},
         {
            .domain = DOMAIN_CUSTOM,
            .supported_params_mask =0,
            .supported_cmds_mask =
            BIT32(EVT_SAVE) | 
            BIT32(EVT_GET),
            .param_ranges={0,0,false},
            .id_range = {.min = 0, .max = CONFIG_CUSTOM_SLOTS - 1, .has_range = true}
             
            
         },
         {
            .domain=DOMAIN_MENU,
            .supported_params_mask =0,
            .supported_cmds_mask =
            BIT32(EVT_SAVE) | 
            BIT32(EVT_GET),
            .param_ranges={0,0,false},
            .id_range = {.min = 0, .max = 5, .has_range = true}
         },
         {
            .domain = DOMAIN_SYSTEM,
            .supported_params_mask = 0,
            .supported_cmds_mask =
            BIT32(EVT_START) |
            BIT32(EVT_STOP) |
            BIT32(EVT_RESET) |
            BIT32(EVT_GET),
            .param_ranges = {0, 0, false},
            .id_range = {.min = 0, .max = 0, .has_range = true}
         },
         {
            .domain = DOMAIN_CLOCK,
            .supported_params_mask =
            BIT64(PARAM_YEAR) |
            BIT64(PARAM_MONTH) |
            BIT64(PARAM_DAY) |
            BIT64(PARAM_HOUR) |
            BIT64(PARAM_MINUTE) |
            BIT64(PARAM_SECOND),
            .supported_cmds_mask =
            BIT32(EVT_SET) |
            BIT32(EVT_GET),
            // El día se valida contra el mes en el dominio (28..31).
            .param_ranges =
            {
                [PARAM_UNKNOW] = PARAM_UNUSED,
                [PARAM_STATE] = PARAM_UNUSED,
                [PARAM_SPEED] = PARAM_UNUSED,
                [PARAM_DUTY] = PARAM_UNUSED,
                [PARAM_TIME] = PARAM_UNUSED,
                [PARAM_YEAR] = {.min = DATETIME_MIN_YEAR, .max = DATETIME_MAX_YEAR, .max_step = 1, .has_range = true},
                [PARAM_MONTH] = {.min = 1, .max = 12, .max_step = 1, .has_range = true},
                [PARAM_DAY] = {.min = 1, .max = 31, .max_step = 1, .has_range = true},
                [PARAM_HOUR] = {.min = 0, .max = 23, .max_step = 1, .has_range = true},
                [PARAM_MINUTE] = {.min = 0, .max = 59, .max_step = 5, .has_range = true},
                [PARAM_SECOND] = {.min = 0, .max = 59, .max_step = 5, .has_range = true}},
            .id_range = {.min = 0, .max = 0, .has_range = true}
         },
         {
            .domain = DOMAIN_OUTPUT,
            .supported_params_mask =
            BIT64(PARAM_STATE) |
            BIT64(PARAM_DUTY) |
            BIT64(PARAM_TIME) |
            BIT64(PARAM_PULSE),
            .supported_cmds_mask =
            BIT32(EVT_SET) |
            BIT32(EVT_GET) |
            BIT32(EVT_START) |
            BIT32(EVT_STOP) |
            BIT32(EVT_SAVE),
            .param_ranges =
            {
                [PARAM_UNKNOW] = PARAM_UNUSED,
                [PARAM_STATE] = {.min = 0, .max = 1, .max_step = 1, .has_range = true},
                [PARAM_SPEED] = PARAM_UNUSED,
                [PARAM_DUTY] = {.min = 0, .max = OUTPUT_MAX_DUTY, .max_step = 5, .has_range = true},
                [PARAM_TIME] = {.min = 0, .max = OUTPUT_MAX_TIME_MS, .max_step = 400, .has_range = true},
                [PARAM_YEAR] = PARAM_UNUSED,
                [PARAM_MONTH] = PARAM_UNUSED,
                [PARAM_DAY] = PARAM_UNUSED,
                [PARAM_HOUR] = PARAM_UNUSED,
                [PARAM_MINUTE] = PARAM_UNUSED,
                [PARAM_SECOND] = PARAM_UNUSED,
                [PARAM_PULSE] = {.min = 1, .max = OUTPUT_MAX_TIME_MS, .max_step = 100, .has_range = true}},
            .id_range = {.min = 0, .max = ACTUATOR_COUNT - 1, .has_range = true}
         },
         {
            .domain = DOMAIN_CONSOLE,
            .supported_params_mask = BIT64(PARAM_LEVEL) | BIT64(PARAM_PASS), // PASS: texto
            .supported_cmds_mask =
            BIT32(EVT_SET) |
            BIT32(EVT_GET) |
            BIT32(EVT_SAVE),
            .param_ranges =
            {
                [PARAM_UNKNOW] = PARAM_UNUSED,
                [PARAM_STATE] = PARAM_UNUSED,
                [PARAM_SPEED] = PARAM_UNUSED,
                [PARAM_DUTY] = PARAM_UNUSED,
                [PARAM_TIME] = PARAM_UNUSED,
                [PARAM_YEAR] = PARAM_UNUSED,
                [PARAM_MONTH] = PARAM_UNUSED,
                [PARAM_DAY] = PARAM_UNUSED,
                [PARAM_HOUR] = PARAM_UNUSED,
                [PARAM_MINUTE] = PARAM_UNUSED,
                [PARAM_SECOND] = PARAM_UNUSED,
                [PARAM_PULSE] = PARAM_UNUSED,
                [PARAM_VALUE] = PARAM_UNUSED,
                [PARAM_COUNTER] = PARAM_UNUSED,
                [PARAM_LOW] = PARAM_UNUSED,
                [PARAM_HIGH] = PARAM_UNUSED,
                [PARAM_ACCEL] = PARAM_UNUSED,
                [PARAM_POS] = PARAM_UNUSED,
                [PARAM_MOVE] = PARAM_UNUSED,
                [PARAM_RUN] = PARAM_UNUSED,
                [PARAM_HOME] = PARAM_UNUSED,
                [PARAM_ORIGIN] = PARAM_UNUSED,
                [PARAM_LEVEL] = {.min = CONSOLE_SILENT, .max = CONSOLE_LEVEL_COUNT - 1, .max_step = 1, .has_range = true}},
            .id_range = {.min = 0, .max = 0, .has_range = true}
         },
         {
            // Pantalla inicial: LINE1/LINE2 son textos (sin rango; los valida el dominio).
            .domain = DOMAIN_SPLASH,
            .supported_params_mask =
            BIT64(PARAM_TIME) |
            BIT64(PARAM_LINE1) |
            BIT64(PARAM_LINE2),
            .supported_cmds_mask =
            BIT32(EVT_SET) |
            BIT32(EVT_GET),
            .param_ranges =
            {
                [PARAM_UNKNOW] = PARAM_UNUSED,
                [PARAM_STATE] = PARAM_UNUSED,
                [PARAM_SPEED] = PARAM_UNUSED,
                [PARAM_DUTY] = PARAM_UNUSED,
                [PARAM_TIME] = {.min = 0, .max = SPLASH_MAX_TIME_MS, .max_step = 100, .has_range = true}},
            .id_range = {.min = 0, .max = 0, .has_range = true}
         },
         {
            // Recetas: STATE (en marcha) es de solo lectura; ADD lleva texto.
            .domain = DOMAIN_RECIPE,
            .supported_params_mask =
            BIT64(PARAM_STATE) |
            BIT64(PARAM_ADD) |
            BIT64(PARAM_STEP) |
            BIT64(PARAM_INSERT) |
            BIT64(PARAM_DELETE) |
            BIT64(PARAM_CYCLES),
            .supported_cmds_mask =
            BIT32(EVT_SET) |
            BIT32(EVT_GET) |
            BIT32(EVT_SAVE) |
            BIT32(EVT_START) |
            BIT32(EVT_STOP),
            .param_ranges =
            {
                [PARAM_UNKNOW] = PARAM_UNUSED,
                [PARAM_STATE] = {.min = 0, .max = 1, .max_step = 0, .has_range = true},
                [PARAM_SPEED] = PARAM_UNUSED,
                [PARAM_DUTY] = PARAM_UNUSED,
                [PARAM_TIME] = PARAM_UNUSED,
                [PARAM_YEAR] = PARAM_UNUSED,
                [PARAM_MONTH] = PARAM_UNUSED,
                [PARAM_DAY] = PARAM_UNUSED,
                [PARAM_HOUR] = PARAM_UNUSED,
                [PARAM_MINUTE] = PARAM_UNUSED,
                [PARAM_SECOND] = PARAM_UNUSED,
                [PARAM_PULSE] = PARAM_UNUSED,
                [PARAM_VALUE] = PARAM_UNUSED,
                [PARAM_COUNTER] = PARAM_UNUSED,
                [PARAM_LOW] = PARAM_UNUSED,
                [PARAM_HIGH] = PARAM_UNUSED,
                [PARAM_ACCEL] = PARAM_UNUSED,
                [PARAM_POS] = PARAM_UNUSED,
                [PARAM_MOVE] = PARAM_UNUSED,
                [PARAM_RUN] = PARAM_UNUSED,
                [PARAM_HOME] = PARAM_UNUSED,
                [PARAM_ORIGIN] = PARAM_UNUSED,
                [PARAM_LEVEL] = PARAM_UNUSED,
                [PARAM_LINE1] = PARAM_UNUSED,
                [PARAM_LINE2] = PARAM_UNUSED,
                [PARAM_ADD] = PARAM_UNUSED,
                [PARAM_STEP] = {.min = 1, .max = CONFIG_RECIPE_STEPS, .max_step = 1, .has_range = true},
                [PARAM_INSERT] = {.min = 1, .max = CONFIG_RECIPE_STEPS, .max_step = 1, .has_range = true},
                [PARAM_DELETE] = {.min = 0, .max = CONFIG_RECIPE_STEPS, .max_step = 1, .has_range = true},
                [PARAM_CYCLES] = {.min = 0, .max = 65535, .max_step = 10, .has_range = true}},
            .id_range = {.min = 0, .max = CONFIG_RECIPE_COUNT - 1, .has_range = true}
         },
         {
            // WiFi: una instancia por red conocida. SSID y PASS son textos (los
            // valida el dominio); STATE, solo lectura; SCAN 1 busca redes.
            .domain = DOMAIN_WIFI,
            .supported_params_mask =
            BIT64(PARAM_STATE) |
            BIT64(PARAM_SSID) |
            BIT64(PARAM_PASS) |
            BIT64(PARAM_SCAN),
            .supported_cmds_mask =
            BIT32(EVT_SET) |
            BIT32(EVT_GET) |
            BIT32(EVT_SAVE) |
            BIT32(EVT_START) |
            BIT32(EVT_STOP),
            .param_ranges =
            {
                [PARAM_UNKNOW] = PARAM_UNUSED,
                [PARAM_STATE] = {.min = 0, .max = 4, .max_step = 0, .has_range = true},
                [PARAM_SPEED] = PARAM_UNUSED,
                [PARAM_DUTY] = PARAM_UNUSED,
                [PARAM_TIME] = PARAM_UNUSED,
                [PARAM_YEAR] = PARAM_UNUSED,
                [PARAM_MONTH] = PARAM_UNUSED,
                [PARAM_DAY] = PARAM_UNUSED,
                [PARAM_HOUR] = PARAM_UNUSED,
                [PARAM_MINUTE] = PARAM_UNUSED,
                [PARAM_SECOND] = PARAM_UNUSED,
                [PARAM_PULSE] = PARAM_UNUSED,
                [PARAM_VALUE] = PARAM_UNUSED,
                [PARAM_COUNTER] = PARAM_UNUSED,
                [PARAM_LOW] = PARAM_UNUSED,
                [PARAM_HIGH] = PARAM_UNUSED,
                [PARAM_ACCEL] = PARAM_UNUSED,
                [PARAM_POS] = PARAM_UNUSED,
                [PARAM_MOVE] = PARAM_UNUSED,
                [PARAM_RUN] = PARAM_UNUSED,
                [PARAM_HOME] = PARAM_UNUSED,
                [PARAM_ORIGIN] = PARAM_UNUSED,
                [PARAM_LEVEL] = PARAM_UNUSED,
                [PARAM_LINE1] = PARAM_UNUSED,
                [PARAM_LINE2] = PARAM_UNUSED,
                [PARAM_ADD] = PARAM_UNUSED,
                [PARAM_STEP] = PARAM_UNUSED,
                [PARAM_INSERT] = PARAM_UNUSED,
                [PARAM_DELETE] = PARAM_UNUSED,
                [PARAM_CYCLES] = PARAM_UNUSED,
                [PARAM_SSID] = PARAM_UNUSED,
                [PARAM_PASS] = PARAM_UNUSED,
                [PARAM_INPUT] = PARAM_UNUSED,
                [PARAM_TARGET] = PARAM_UNUSED,
                [PARAM_TARE] = PARAM_UNUSED,
                [PARAM_RSHORT] = PARAM_UNUSED,
                [PARAM_ROVER] = PARAM_UNUSED,
                [PARAM_BAGSD] = PARAM_UNUSED,
                [PARAM_ACCEPT] = PARAM_UNUSED,
                [PARAM_DOUBLE] = PARAM_UNUSED,
                [PARAM_CAL] = PARAM_UNUSED,
                [PARAM_FACTOR] = PARAM_UNUSED,
                [PARAM_RAW] = PARAM_UNUSED,
                [PARAM_VERIFY] = PARAM_UNUSED,
                [PARAM_VBOOST] = PARAM_UNUSED,
                [PARAM_VSPAN] = PARAM_UNUSED,
                [PARAM_KREAL] = PARAM_UNUSED,
                [PARAM_PIECES] = PARAM_UNUSED,
                [PARAM_CV] = PARAM_UNUSED,
                [PARAM_NOISE] = PARAM_UNUSED,
                [PARAM_SCAN] = {.min = 1, .max = 1, .max_step = 0, .has_range = true}},
            .id_range = {.min = 0, .max = CONFIG_WIFI_NETWORKS - 1, .has_range = true}
         },
         {
            // Contadores: STATE (en marcha) es de solo lectura.
            .domain = DOMAIN_COUNTER,
            .supported_params_mask =
            BIT64(PARAM_STATE) |
            BIT64(PARAM_VALUE) |
            BIT64(PARAM_INPUT),
            .supported_cmds_mask =
            BIT32(EVT_SET) |
            BIT32(EVT_GET) |
            BIT32(EVT_SAVE) |
            BIT32(EVT_START) |
            BIT32(EVT_STOP),
            .param_ranges =
            {
                [PARAM_UNKNOW] = PARAM_UNUSED,
                [PARAM_STATE] = {.min = 0, .max = 1, .max_step = 0, .has_range = true},
                [PARAM_SPEED] = PARAM_UNUSED,
                [PARAM_DUTY] = PARAM_UNUSED,
                [PARAM_TIME] = PARAM_UNUSED,
                [PARAM_YEAR] = PARAM_UNUSED,
                [PARAM_MONTH] = PARAM_UNUSED,
                [PARAM_DAY] = PARAM_UNUSED,
                [PARAM_HOUR] = PARAM_UNUSED,
                [PARAM_MINUTE] = PARAM_UNUSED,
                [PARAM_SECOND] = PARAM_UNUSED,
                [PARAM_PULSE] = PARAM_UNUSED,
                [PARAM_VALUE] = {.min = 0, .max = SENSOR_LIMIT, .max_step = 1, .has_range = true},
                [PARAM_COUNTER] = PARAM_UNUSED,
                [PARAM_LOW] = PARAM_UNUSED,
                [PARAM_HIGH] = PARAM_UNUSED,
                [PARAM_ACCEL] = PARAM_UNUSED,
                [PARAM_POS] = PARAM_UNUSED,
                [PARAM_MOVE] = PARAM_UNUSED,
                [PARAM_RUN] = PARAM_UNUSED,
                [PARAM_HOME] = PARAM_UNUSED,
                [PARAM_ORIGIN] = PARAM_UNUSED,
                [PARAM_LEVEL] = PARAM_UNUSED,
                [PARAM_LINE1] = PARAM_UNUSED,
                [PARAM_LINE2] = PARAM_UNUSED,
                [PARAM_ADD] = PARAM_UNUSED,
                [PARAM_STEP] = PARAM_UNUSED,
                [PARAM_INSERT] = PARAM_UNUSED,
                [PARAM_DELETE] = PARAM_UNUSED,
                [PARAM_CYCLES] = PARAM_UNUSED,
                [PARAM_SSID] = PARAM_UNUSED,
                [PARAM_PASS] = PARAM_UNUSED,
                [PARAM_INPUT] = {.min = -1, .max = SENSOR_COUNT - 1, .max_step = 1, .has_range = true}},
            .id_range = {.min = 0, .max = CONFIG_COUNTER_COUNT - 1, .has_range = true}
         },
        // DOMMAIN SCALE ***
        {
            .domain = DOMAIN_SCALE,
            .supported_params_mask =
            BIT64(PARAM_STATE) |
            BIT64(PARAM_VALUE) |
            BIT64(PARAM_ADD) |
            BIT64(PARAM_TARE) |
            BIT64(PARAM_CAL) |
            BIT64(PARAM_FACTOR) |
            BIT64(PARAM_RAW),
            .supported_cmds_mask =
            BIT32(EVT_SET) |
            BIT32(EVT_GET) |
            BIT32(EVT_SAVE),
            .param_ranges =
            {
                [PARAM_UNKNOW] = PARAM_UNUSED,
                [PARAM_STATE] = {.min = 0, .max = 1, .max_step = 0, .has_range = true},
                [PARAM_SPEED] = PARAM_UNUSED,
                [PARAM_DUTY] = PARAM_UNUSED,
                [PARAM_TIME] = PARAM_UNUSED,
                [PARAM_YEAR] = PARAM_UNUSED,
                [PARAM_MONTH] = PARAM_UNUSED,
                [PARAM_DAY] = PARAM_UNUSED,
                [PARAM_HOUR] = PARAM_UNUSED,
                [PARAM_MINUTE] = PARAM_UNUSED,
                [PARAM_SECOND] = PARAM_UNUSED,
                [PARAM_PULSE] = PARAM_UNUSED,
                [PARAM_VALUE] = {.min = -3000000, .max = 3000000, .max_step = 0, .has_range = true},
                [PARAM_COUNTER] = PARAM_UNUSED,
                [PARAM_LOW] = PARAM_UNUSED,
                [PARAM_HIGH] = PARAM_UNUSED,
                [PARAM_ACCEL] = PARAM_UNUSED,
                [PARAM_POS] = PARAM_UNUSED,
                [PARAM_MOVE] = PARAM_UNUSED,
                [PARAM_RUN] = PARAM_UNUSED,
                [PARAM_HOME] = PARAM_UNUSED,
                [PARAM_ORIGIN] = PARAM_UNUSED,
                [PARAM_LEVEL] = PARAM_UNUSED,
                [PARAM_LINE1] = PARAM_UNUSED,
                [PARAM_LINE2] = PARAM_UNUSED,
                [PARAM_ADD] = {.min = -3000000, .max = 3000000, .max_step = 1000, .has_range = true},
                [PARAM_STEP] = PARAM_UNUSED,
                [PARAM_INSERT] = PARAM_UNUSED,
                [PARAM_DELETE] = PARAM_UNUSED,
                [PARAM_CYCLES] = PARAM_UNUSED,
                [PARAM_SSID] = PARAM_UNUSED,
                [PARAM_PASS] = PARAM_UNUSED,
                [PARAM_INPUT] = PARAM_UNUSED,
                [PARAM_TARGET] = PARAM_UNUSED,
                [PARAM_TARE] = {.min = 1, .max = 1, .max_step = 0, .has_range = true},
                [PARAM_RSHORT] = PARAM_UNUSED,
                [PARAM_ROVER] = PARAM_UNUSED,
                [PARAM_BAGSD] = PARAM_UNUSED,
                [PARAM_ACCEPT] = PARAM_UNUSED,
                [PARAM_DOUBLE] = PARAM_UNUSED,
                [PARAM_CAL] = {.min = 50, .max = 2000, .max_step = 50, .has_range = true},
                [PARAM_FACTOR] = {.min = -50000000, .max = 50000000, .max_step = 0, .has_range = true},
                [PARAM_RAW] = {.min = -8388608, .max = 8388607, .max_step = 0, .has_range = true}},
            .id_range = {.min = 0, .max = 0, .has_range = true}},
        // DOMMAIN SAMPLE ***
        {
            .domain = DOMAIN_SAMPLE,
            .supported_params_mask =
            BIT64(PARAM_STATE) |
            BIT64(PARAM_COUNTER) |
            BIT64(PARAM_TARGET) |
            BIT64(PARAM_RSHORT) |
            BIT64(PARAM_ROVER) |
            BIT64(PARAM_BAGSD) |
            BIT64(PARAM_ACCEPT) |
            BIT64(PARAM_LOW) |
            BIT64(PARAM_HIGH) |
            BIT64(PARAM_DOUBLE),
            .supported_cmds_mask =
            BIT32(EVT_START) |
            BIT32(EVT_STOP) |
            BIT32(EVT_SET) |
            BIT32(EVT_GET) |
            BIT32(EVT_SAVE),
            .param_ranges =
            {
                [PARAM_UNKNOW] = PARAM_UNUSED,
                [PARAM_STATE] = {.min = 0, .max = 4, .max_step = 0, .has_range = true},
                [PARAM_SPEED] = PARAM_UNUSED,
                [PARAM_DUTY] = PARAM_UNUSED,
                [PARAM_TIME] = PARAM_UNUSED,
                [PARAM_YEAR] = PARAM_UNUSED,
                [PARAM_MONTH] = PARAM_UNUSED,
                [PARAM_DAY] = PARAM_UNUSED,
                [PARAM_HOUR] = PARAM_UNUSED,
                [PARAM_MINUTE] = PARAM_UNUSED,
                [PARAM_SECOND] = PARAM_UNUSED,
                [PARAM_PULSE] = PARAM_UNUSED,
                [PARAM_VALUE] = PARAM_UNUSED,
                [PARAM_COUNTER] = {.min = 0, .max = 500, .max_step = 0, .has_range = true},
                [PARAM_LOW] = {.min = 10, .max = 95, .max_step = 5, .has_range = true},
                [PARAM_HIGH] = {.min = 105, .max = 300, .max_step = 5, .has_range = true},
                [PARAM_ACCEL] = PARAM_UNUSED,
                [PARAM_POS] = PARAM_UNUSED,
                [PARAM_MOVE] = PARAM_UNUSED,
                [PARAM_RUN] = PARAM_UNUSED,
                [PARAM_HOME] = PARAM_UNUSED,
                [PARAM_ORIGIN] = PARAM_UNUSED,
                [PARAM_LEVEL] = PARAM_UNUSED,
                [PARAM_LINE1] = PARAM_UNUSED,
                [PARAM_LINE2] = PARAM_UNUSED,
                [PARAM_ADD] = PARAM_UNUSED,
                [PARAM_STEP] = PARAM_UNUSED,
                [PARAM_INSERT] = PARAM_UNUSED,
                [PARAM_DELETE] = PARAM_UNUSED,
                [PARAM_CYCLES] = PARAM_UNUSED,
                [PARAM_SSID] = PARAM_UNUSED,
                [PARAM_PASS] = PARAM_UNUSED,
                [PARAM_INPUT] = PARAM_UNUSED,
                [PARAM_TARGET] = {.min = 1, .max = 2000, .max_step = 10, .has_range = true},
                [PARAM_TARE] = PARAM_UNUSED,
                [PARAM_RSHORT] = {.min = 1, .max = 500000, .max_step = 100, .has_range = true},
                [PARAM_ROVER] = {.min = 1, .max = 1000000, .max_step = 1000, .has_range = true},
                [PARAM_BAGSD] = {.min = 0, .max = 5000, .max_step = 10, .has_range = true},
                [PARAM_ACCEPT] = {.min = 0, .max = 1, .max_step = 1, .has_range = true},
                [PARAM_DOUBLE] = {.min = 110, .max = 500, .max_step = 10, .has_range = true}},
            .id_range = {.min = 0, .max = 0, .has_range = true}},
        // DOMAIN LOG ***
        {
            .domain = DOMAIN_LOG,
            .supported_params_mask =
            BIT64(PARAM_STATE) |
            BIT64(PARAM_VALUE) |
            BIT64(PARAM_COUNTER) |
            BIT64(PARAM_DELETE),
            .supported_cmds_mask =
            BIT32(EVT_SET) |
            BIT32(EVT_GET),
            .param_ranges =
            {
                [PARAM_UNKNOW] = PARAM_UNUSED,
                [PARAM_STATE] = {.min = 0, .max = 1, .max_step = 0, .has_range = true},
                [PARAM_SPEED] = PARAM_UNUSED,
                [PARAM_DUTY] = PARAM_UNUSED,
                [PARAM_TIME] = PARAM_UNUSED,
                [PARAM_YEAR] = PARAM_UNUSED,
                [PARAM_MONTH] = PARAM_UNUSED,
                [PARAM_DAY] = PARAM_UNUSED,
                [PARAM_HOUR] = PARAM_UNUSED,
                [PARAM_MINUTE] = PARAM_UNUSED,
                [PARAM_SECOND] = PARAM_UNUSED,
                [PARAM_PULSE] = PARAM_UNUSED,
                [PARAM_VALUE] = {.min = 0, .max = 100, .max_step = 0, .has_range = true},
                [PARAM_COUNTER] = {.min = 0, .max = 1000000, .max_step = 0, .has_range = true},
                [PARAM_LOW] = PARAM_UNUSED,
                [PARAM_HIGH] = PARAM_UNUSED,
                [PARAM_ACCEL] = PARAM_UNUSED,
                [PARAM_POS] = PARAM_UNUSED,
                [PARAM_MOVE] = PARAM_UNUSED,
                [PARAM_RUN] = PARAM_UNUSED,
                [PARAM_HOME] = PARAM_UNUSED,
                [PARAM_ORIGIN] = PARAM_UNUSED,
                [PARAM_LEVEL] = PARAM_UNUSED,
                [PARAM_LINE1] = PARAM_UNUSED,
                [PARAM_LINE2] = PARAM_UNUSED,
                [PARAM_ADD] = PARAM_UNUSED,
                [PARAM_STEP] = PARAM_UNUSED,
                [PARAM_INSERT] = PARAM_UNUSED,
                [PARAM_DELETE] = {.min = 1, .max = 1, .max_step = 0, .has_range = true}},
            .id_range = {.min = 0, .max = 3, .has_range = true}},
        // DOMAIN PACK ***
        {
            .domain = DOMAIN_PACK,
            .supported_params_mask =
            BIT64(PARAM_STATE) |
            BIT64(PARAM_COUNTER) |
            BIT64(PARAM_TARE) |
            BIT64(PARAM_VERIFY) |
            BIT64(PARAM_VBOOST) |
            BIT64(PARAM_VSPAN) |
            BIT64(PARAM_KREAL) |
            BIT64(PARAM_LOT),
            .supported_cmds_mask =
            BIT32(EVT_START) |
            BIT32(EVT_STOP) |
            BIT32(EVT_SET) |
            BIT32(EVT_GET) |
            BIT32(EVT_SAVE),
            .param_ranges =
            {
                [PARAM_UNKNOW] = PARAM_UNUSED,
                [PARAM_STATE] = {.min = 0, .max = 4, .max_step = 0, .has_range = true},
                [PARAM_SPEED] = PARAM_UNUSED,
                [PARAM_DUTY] = PARAM_UNUSED,
                [PARAM_TIME] = PARAM_UNUSED,
                [PARAM_YEAR] = PARAM_UNUSED,
                [PARAM_MONTH] = PARAM_UNUSED,
                [PARAM_DAY] = PARAM_UNUSED,
                [PARAM_HOUR] = PARAM_UNUSED,
                [PARAM_MINUTE] = PARAM_UNUSED,
                [PARAM_SECOND] = PARAM_UNUSED,
                [PARAM_PULSE] = PARAM_UNUSED,
                [PARAM_VALUE] = PARAM_UNUSED,
                [PARAM_COUNTER] = {.min = 0, .max = 65535, .max_step = 0, .has_range = true},
                [PARAM_LOW] = PARAM_UNUSED,
                [PARAM_HIGH] = PARAM_UNUSED,
                [PARAM_ACCEL] = PARAM_UNUSED,
                [PARAM_POS] = PARAM_UNUSED,
                [PARAM_MOVE] = PARAM_UNUSED,
                [PARAM_RUN] = PARAM_UNUSED,
                [PARAM_HOME] = PARAM_UNUSED,
                [PARAM_ORIGIN] = PARAM_UNUSED,
                [PARAM_LEVEL] = PARAM_UNUSED,
                [PARAM_LINE1] = PARAM_UNUSED,
                [PARAM_LINE2] = PARAM_UNUSED,
                [PARAM_ADD] = PARAM_UNUSED,
                [PARAM_STEP] = PARAM_UNUSED,
                [PARAM_INSERT] = PARAM_UNUSED,
                [PARAM_DELETE] = PARAM_UNUSED,
                [PARAM_CYCLES] = PARAM_UNUSED,
                [PARAM_SSID] = PARAM_UNUSED,
                [PARAM_PASS] = PARAM_UNUSED,
                [PARAM_INPUT] = PARAM_UNUSED,
                [PARAM_TARGET] = PARAM_UNUSED,
                [PARAM_TARE] = {.min = 1, .max = 1, .max_step = 0, .has_range = true},
                [PARAM_RSHORT] = PARAM_UNUSED,
                [PARAM_ROVER] = PARAM_UNUSED,
                [PARAM_BAGSD] = PARAM_UNUSED,
                [PARAM_ACCEPT] = PARAM_UNUSED,
                [PARAM_DOUBLE] = PARAM_UNUSED,
                [PARAM_CAL] = PARAM_UNUSED,
                [PARAM_FACTOR] = PARAM_UNUSED,
                [PARAM_RAW] = PARAM_UNUSED,
                [PARAM_VERIFY] = {.min = 0, .max = 10000, .max_step = 10, .has_range = true},
                [PARAM_VBOOST] = {.min = 1, .max = 1000, .max_step = 1, .has_range = true},
                [PARAM_VSPAN] = {.min = 0, .max = 10000, .max_step = 10, .has_range = true},
                [PARAM_KREAL] = {.min = 0, .max = 2000, .max_step = 1, .has_range = true},
                [PARAM_PIECES] = PARAM_UNUSED,
                [PARAM_CV] = PARAM_UNUSED,
                [PARAM_NOISE] = PARAM_UNUSED,
                [PARAM_SCAN] = PARAM_UNUSED,
                [PARAM_LOT] = {.min = -1, .max = 9999, .max_step = 100, .has_range = true}},
            .id_range = {.min = 0, .max = 0, .has_range = true}},
        // DOMAIN BULK ***
        {
            .domain = DOMAIN_BULK,
            .supported_params_mask =
            BIT64(PARAM_STATE) |
            BIT64(PARAM_VALUE) |
            BIT64(PARAM_COUNTER) |
            BIT64(PARAM_TARGET) |
            BIT64(PARAM_TARE) |
            BIT64(PARAM_PIECES) |
            BIT64(PARAM_CV) |
            BIT64(PARAM_NOISE),
            .supported_cmds_mask =
            BIT32(EVT_START) |
            BIT32(EVT_STOP) |
            BIT32(EVT_SET) |
            BIT32(EVT_GET) |
            BIT32(EVT_SAVE),
            .param_ranges =
            {
                [PARAM_UNKNOW] = PARAM_UNUSED,
                [PARAM_STATE] = {.min = 0, .max = 3, .max_step = 0, .has_range = true},
                [PARAM_SPEED] = PARAM_UNUSED,
                [PARAM_DUTY] = PARAM_UNUSED,
                [PARAM_TIME] = PARAM_UNUSED,
                [PARAM_YEAR] = PARAM_UNUSED,
                [PARAM_MONTH] = PARAM_UNUSED,
                [PARAM_DAY] = PARAM_UNUSED,
                [PARAM_HOUR] = PARAM_UNUSED,
                [PARAM_MINUTE] = PARAM_UNUSED,
                [PARAM_SECOND] = PARAM_UNUSED,
                [PARAM_PULSE] = PARAM_UNUSED,
                [PARAM_VALUE] = {.min = 0, .max = 1000000, .max_step = 0, .has_range = true},
                [PARAM_COUNTER] = {.min = 0, .max = 65535, .max_step = 0, .has_range = true},
                [PARAM_LOW] = PARAM_UNUSED,
                [PARAM_HIGH] = PARAM_UNUSED,
                [PARAM_ACCEL] = PARAM_UNUSED,
                [PARAM_POS] = PARAM_UNUSED,
                [PARAM_MOVE] = PARAM_UNUSED,
                [PARAM_RUN] = PARAM_UNUSED,
                [PARAM_HOME] = PARAM_UNUSED,
                [PARAM_ORIGIN] = PARAM_UNUSED,
                [PARAM_LEVEL] = PARAM_UNUSED,
                [PARAM_LINE1] = PARAM_UNUSED,
                [PARAM_LINE2] = PARAM_UNUSED,
                [PARAM_ADD] = PARAM_UNUSED,
                [PARAM_STEP] = PARAM_UNUSED,
                [PARAM_INSERT] = PARAM_UNUSED,
                [PARAM_DELETE] = PARAM_UNUSED,
                [PARAM_CYCLES] = PARAM_UNUSED,
                [PARAM_SSID] = PARAM_UNUSED,
                [PARAM_PASS] = PARAM_UNUSED,
                [PARAM_INPUT] = PARAM_UNUSED,
                [PARAM_TARGET] = {.min = 0, .max = 100000, .max_step = 100, .has_range = true},
                [PARAM_TARE] = {.min = 1, .max = 1, .max_step = 0, .has_range = true},
                [PARAM_RSHORT] = PARAM_UNUSED,
                [PARAM_ROVER] = PARAM_UNUSED,
                [PARAM_BAGSD] = PARAM_UNUSED,
                [PARAM_ACCEPT] = PARAM_UNUSED,
                [PARAM_DOUBLE] = PARAM_UNUSED,
                [PARAM_CAL] = PARAM_UNUSED,
                [PARAM_FACTOR] = PARAM_UNUSED,
                [PARAM_RAW] = PARAM_UNUSED,
                [PARAM_VERIFY] = PARAM_UNUSED,
                [PARAM_VBOOST] = PARAM_UNUSED,
                [PARAM_VSPAN] = PARAM_UNUSED,
                [PARAM_KREAL] = PARAM_UNUSED,
                [PARAM_PIECES] = {.min = 1, .max = 1000, .max_step = 10, .has_range = true},
                [PARAM_CV] = {.min = 1, .max = 200, .max_step = 5, .has_range = true},
                [PARAM_NOISE] = {.min = 1, .max = 1000, .max_step = 5, .has_range = true}},
            .id_range = {.min = 0, .max = 0, .has_range = true}},
        // DOMAIN POWER *** STOP apaga; TIME: apagado automático en minutos
        {
            .domain = DOMAIN_POWER,
            .supported_params_mask =
            BIT64(PARAM_TIME),
            .supported_cmds_mask =
            BIT32(EVT_STOP) |
            BIT32(EVT_SET) |
            BIT32(EVT_GET),
            .param_ranges =
            {
                [PARAM_UNKNOW] = PARAM_UNUSED,
                [PARAM_STATE] = PARAM_UNUSED,
                [PARAM_SPEED] = PARAM_UNUSED,
                [PARAM_DUTY] = PARAM_UNUSED,
                [PARAM_TIME] = {.min = 0, .max = POWER_AUTO_OFF_MAX_MIN, .max_step = 5, .has_range = true}},
            .id_range = {.min = 0, .max = 0, .has_range = true}},
};

const DomainCapabilities *
get_domain_capabilities(DomainType domain)
{
    for (size_t i = 0;
         i < sizeof(domain_table) / sizeof(domain_table[0]);
         i++)
    {
        if (domain_table[i].domain == domain)
            return &domain_table[i];
    }

    return NULL;
}

bool validate_domain_capabilities_table(void)
{
    Console_Print(MSG_DBG, "validando capabilities");
    size_t table_size =
        sizeof(domain_table) / sizeof(domain_table[0]);

    // Cada dominio real necesita su fila, una sola. DOMAIN_UNKNOW no es un
    // dominio y DOMAIN_MOTOR no existe en este equipo (solo lo usan los tests):
    // ninguno de los dos tiene fila.
    for (uint8_t d = 0; d < DOMAIN_COUNT; d++)
    {
        if (d == DOMAIN_UNKNOW || d == DOMAIN_MOTOR)
            continue;

        uint8_t rows = 0;
        for (size_t i = 0; i < table_size; i++)
        {
            if (domain_table[i].domain == d)
                rows++;
        }
        if (rows != 1)
        {
            Console_Print(MSG_ERR, "Domain %s: %u capability rows (expected 1)",
                          domain_toString(static_cast<DomainType>(d)), static_cast<unsigned>(rows));
            return false;
        }
    }

    for (size_t i = 0; i < table_size; i++)
    {
        const DomainCapabilities *caps = &domain_table[i];

        if (caps->domain >= DOMAIN_COUNT)
        {
            Console_Print(MSG_ERR, "Domain out of range");
            return false;
        }

        if (caps->supported_cmds_mask &
            ~(BIT32(EVT_COUNT) - 1))
        {
            Console_Print(MSG_ERR, "Invalid event command mask");
            return false;
        }

        if (caps->supported_params_mask &
            ~(BIT64(PARAM_COUNT) - 1))
        {
            Console_Print(MSG_ERR, "Invalid param command mask");

            return false;
        }

        // Validación de rango de instancias del dominio
        if (!caps->id_range.has_range)
        {
            Console_Print(MSG_ERR, "Domain without ID range");
            return false;
        }
        if (caps->id_range.has_range)
        {
            if (caps->id_range.min > caps->id_range.max)
            {
                Console_Print(MSG_ERR, "Invalid domain ID range");
                return false;
            }
        }

        for (uint8_t p = 0; p < PARAM_COUNT; p++)
        {
            bool param_supported =
                (caps->supported_params_mask & BIT64(p)) != 0;

            ParamRange range = caps->param_ranges[p];

            if (param_supported)
            {
                if (range.has_range)
                {
                    if (range.min > range.max)
                    {
                        Console_Print(MSG_ERR, "Invalid range");
                        return false;
                    }
                }
            }
            else
            {
                if (range.has_range)
                {
                    Console_Print(MSG_ERR, "Range defined but param not supported");
                    return false;
                }
            }
        }
    }
    Console_Print(MSG_DBG, "Ok. Capabilities");
    return true;
}

const DomainCapabilities* get_domain_caps(DomainType domain)
{
    for (size_t i = 0; i < ARRAY_SIZE(domain_table); i++)
    {
        if (domain_table[i].domain == domain)
            return &domain_table[i];
    }
    return NULL;
}

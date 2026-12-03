#include "machine_config.h"
#include <string.h>
#include "lib/utils/utils.h"
#include "modules/console/console.h"

void config_defaults_custom(MachineConfig *cfg)
{
    memset(cfg->customer, 0, sizeof(cfg->customer));
    for (uint8_t i = 0; i < CONFIG_CUSTOM_SLOTS; i++)
        utils_strcopy_safe(cfg->customer[i], "--", sizeof(cfg->customer[i]));
}

void config_defaults_output(MachineConfig *cfg)
{
    memset(cfg->out, 0, sizeof(cfg->out));
    for (uint8_t i = 0; i < CONFIG_OUTPUT_COUNT; i++)
    {
        cfg->out[i].time_ms = 1000;
        cfg->out[i].duty = 50;
    }
}

void config_defaults_sensor(MachineConfig *cfg)
{
    memset(cfg->sensor, 0, sizeof(cfg->sensor));
    for (uint8_t i = 0; i < CONFIG_SENSOR_COUNT; i++)
    {
        cfg->sensor[i].low = SENSOR_TABLE[i].default_low;
        cfg->sensor[i].high = SENSOR_TABLE[i].default_high;
    }
}

void config_defaults_motor(MachineConfig *cfg)
{
    memset(cfg->motor, 0, sizeof(cfg->motor));
    for (uint8_t i = 0; i < CONFIG_MOTOR_COUNT; i++)
    {
        cfg->motor[i].speed = 800;
        cfg->motor[i].accel = 2000;
        cfg->motor[i].home_dir = -1;
    }
}

void config_defaults_console(MachineConfig *cfg)
{
    memset(&cfg->console, 0, sizeof(cfg->console));
    cfg->console.level = CONSOLE_DEFAULT_LEVEL;
}

void config_defaults_splash(MachineConfig *cfg)
{
    memset(&cfg->splash, 0, sizeof(cfg->splash));
    utils_strcopy_safe(cfg->splash.line1, "Firmware V100", sizeof(cfg->splash.line1));
    utils_strcopy_safe(cfg->splash.line2, "Iniciando...", sizeof(cfg->splash.line2));
    cfg->splash.time_ms = 2000;
}

void config_defaults_recipe(MachineConfig *cfg, uint8_t index)
{
    if (index >= CONFIG_RECIPE_COUNT)
        return;
    memset(&cfg->recipe[index], 0, sizeof(cfg->recipe[index]));
    cfg->recipe[index].cycles = 1;
}

void config_defaults_wifi(MachineConfig *cfg)
{
    memset(&cfg->wifi, 0, sizeof(cfg->wifi)); // sin red, sin conexión al arrancar
}

void config_defaults_counter(MachineConfig *cfg)
{
    for (uint8_t i = 0; i < CONFIG_COUNTER_COUNT; i++)
        cfg->counter.input[i] = -1; // sin entrada
}

void machine_config_set_defaults(MachineConfig *cfg)
{
    memset(cfg, 0, sizeof(*cfg));
    config_defaults_custom(cfg);
    config_defaults_output(cfg);
    config_defaults_sensor(cfg);
    config_defaults_motor(cfg);
    config_defaults_console(cfg);
    config_defaults_splash(cfg);
    for (uint8_t i = 0; i < CONFIG_RECIPE_COUNT; i++)
        config_defaults_recipe(cfg, i);
    config_defaults_wifi(cfg);
    config_defaults_counter(cfg);
}

#include "machine_config.h"
#include <string.h>
#include "lib/utils/utils.h"

void machine_config_set_defaults(MachineConfig *cfg)
{
    memset(cfg, 0, sizeof(*cfg));

    for (uint8_t i = 0; i < CONFIG_CUSTOM_SLOTS; i++)
        utils_strcopy_safe(cfg->customer[i], "--", sizeof(cfg->customer[i]));

    for (uint8_t i = 0; i < CONFIG_LED_COUNT; i++)
    {
        cfg->led[i].time_ms = 1000;
        cfg->led[i].duty = 50;
    }

    for (uint8_t i = 0; i < CONFIG_OUTPUT_COUNT; i++)
    {
        cfg->out[i].time_ms = 1000;
        cfg->out[i].duty = 50;
    }

    for (uint8_t i = 0; i < CONFIG_SENSOR_COUNT; i++)
    {
        cfg->sensor[i].low = SENSOR_TABLE[i].default_low;
        cfg->sensor[i].high = SENSOR_TABLE[i].default_high;
    }

    for (uint8_t i = 0; i < CONFIG_MOTOR_COUNT; i++)
    {
        cfg->motor[i].speed = 800;
        cfg->motor[i].accel = 2000;
        cfg->motor[i].home_dir = -1;
    }
}

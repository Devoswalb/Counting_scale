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

void config_defaults_sample(MachineConfig *cfg)
{
    cfg->sample.target = 30;
    cfg->sample.risk_short_ppm = 1000; // 1/1000 (acordado)
    cfg->sample.risk_over_ppm = 50000; // 5 % (acordado)
    cfg->sample.bag_sd_cg = 0;         // sin medir todavía
    cfg->sample.piece_lo_pct = 50;
    cfg->sample.piece_hi_pct = 150;
    cfg->sample.double_hi_pct = 250;
}

void config_defaults_scale(MachineConfig *cfg)
{
    cfg->scale.counts_per_g = 1000.0f; // orientativo hasta calibrar
    cfg->scale.zero_counts = 0.0f;
    cfg->scale.cal_mass_g = 200; // la pesa disponible
    cfg->scale.calibrated = 0;
    cfg->scale.cal_id = 0;
}

void config_defaults_pack(MachineConfig *cfg)
{
    cfg->pack.verify_every = 100; // acordado
    cfg->pack.boost_every = 5;
    cfg->pack.boost_span = 50;
    cfg->pack.last_lot = 0;
}

void config_defaults_bulk(MachineConfig *cfg)
{
    cfg->bulk.sample_pieces = 30;
    cfg->bulk.cv_permil = 20; // 2 %: etiquetas troqueladas, sin medir todavía
    cfg->bulk.noise_mg = 20;  // lectura estable del HX711 (por medir en el equipo)
    cfg->bulk.target = 0;
}

void config_defaults_power(MachineConfig *cfg)
{
    cfg->power.auto_off_min = 15; // acordado (2026-12-12)
}

void machine_config_set_defaults(MachineConfig *cfg)
{
    memset(cfg, 0, sizeof(*cfg));
    config_defaults_custom(cfg);
    config_defaults_output(cfg);
    config_defaults_sensor(cfg);
    config_defaults_console(cfg);
    config_defaults_splash(cfg);
    for (uint8_t i = 0; i < CONFIG_RECIPE_COUNT; i++)
        config_defaults_recipe(cfg, i);
    config_defaults_wifi(cfg);
    config_defaults_counter(cfg);
    config_defaults_sample(cfg);
    config_defaults_scale(cfg);
    config_defaults_pack(cfg);
    config_defaults_bulk(cfg);
    config_defaults_power(cfg);
}

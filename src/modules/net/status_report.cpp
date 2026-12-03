#include "status_report.h"

#include <Arduino.h>
#include <stdarg.h>
#include <stdio.h>

#include "config/actuators.h"
#include "config/machine_config.h"
#include "config/motors.h"
#include "config/sensors.h"
#include "core/fsm/machine.h"
#include "modules/system/system.h"
#include "net.h"

namespace
{
// Escritura acumulada con control de desbordamiento.
struct Writer
{
    char *out;
    size_t size;
    size_t len;
    bool overflow;

    void add(const char *format, ...)
    {
        if (overflow)
            return;
        va_list args;
        va_start(args, format);
        const int n = vsnprintf(out + len, size - len, format, args);
        va_end(args);
        if (n < 0 || static_cast<size_t>(n) >= size - len)
            overflow = true;
        else
            len += static_cast<size_t>(n);
    }
};

const char *const MOTOR_STATES[] = {"IDLE", "MOVING", "RUNNING", "HOMING"};

int32_t get(DomainType domain, uint8_t id, ParamType param, int32_t fallback = 0)
{
    int32_t value = fallback;
    return machine_get_param(domain, id, param, &value) ? value : fallback;
}

void add_clock(Writer &w)
{
    int32_t f[6];
    const ParamType params[6] = {PARAM_YEAR, PARAM_MONTH, PARAM_DAY, PARAM_HOUR, PARAM_MINUTE, PARAM_SECOND};
    for (int i = 0; i < 6; i++)
    {
        if (!machine_get_param(DOMAIN_CLOCK, 0, params[i], &f[i]))
        {
            w.add("\"clock\":null,");
            return;
        }
    }
    w.add("\"clock\":\"%04ld-%02ld-%02ld %02ld:%02ld:%02ld\",", static_cast<long>(f[0]), static_cast<long>(f[1]),
          static_cast<long>(f[2]), static_cast<long>(f[3]), static_cast<long>(f[4]), static_cast<long>(f[5]));
}

void add_recipe(Writer &w)
{
    for (uint8_t id = 0; id < CONFIG_RECIPE_COUNT; id++)
    {
        if (get(DOMAIN_RECIPE, id, PARAM_STATE))
        {
            w.add("\"recipe\":{\"id\":%u,\"step\":%ld},", static_cast<unsigned>(id),
                  static_cast<long>(get(DOMAIN_RECIPE, id, PARAM_STEP)));
            return;
        }
    }
    w.add("\"recipe\":null,");
}
} // namespace

size_t status_report_json(char *out, size_t size)
{
    if (!out || size == 0)
        return 0;
    Writer w{out, size, 0, false};
    out[0] = '\0';

    w.add("{\"fw\":\"%s\",\"uptime\":%lu,\"state\":\"%s\",\"fault\":\"%s\",", FIRMWARE_VERSION,
          static_cast<unsigned long>(millis() / 1000), machine_state_name(machine_get_state()),
          machine_fault_name(machine_get_fault()));
    add_clock(w);
    add_recipe(w);

    w.add("\"motors\":[");
    for (uint8_t i = 0; i < MOTOR_COUNT; i++)
    {
        const int32_t st = get(DOMAIN_MOTOR, i, PARAM_STATE);
        w.add("%s{\"id\":%u,\"name\":\"%s\",\"state\":\"%s\",\"pos\":%ld,\"speed\":%ld}", i ? "," : "",
              static_cast<unsigned>(i), MOTOR_TABLE[i].name, (st >= 0 && st <= 3) ? MOTOR_STATES[st] : "?",
              static_cast<long>(get(DOMAIN_MOTOR, i, PARAM_POS)), static_cast<long>(get(DOMAIN_MOTOR, i, PARAM_SPEED)));
    }

    w.add("],\"sensors\":[");
    for (uint8_t i = 0; i < SENSOR_COUNT; i++)
    {
        w.add("%s{\"id\":%u,\"name\":\"%s\",\"state\":%ld,\"value\":%ld,\"count\":%ld,\"unit\":\"%s\"}", i ? "," : "",
              static_cast<unsigned>(i), SENSOR_TABLE[i].name, static_cast<long>(get(DOMAIN_SENSOR, i, PARAM_STATE)),
              static_cast<long>(get(DOMAIN_SENSOR, i, PARAM_VALUE)),
              static_cast<long>(get(DOMAIN_SENSOR, i, PARAM_COUNTER)), SENSOR_TABLE[i].unit);
    }

    w.add("],\"outputs\":[");
    for (uint8_t i = 0; i < ACTUATOR_COUNT; i++)
    {
        w.add("%s{\"id\":%u,\"name\":\"%s\",\"pwm\":%s,\"state\":%ld,\"duty\":%ld}", i ? "," : "",
              static_cast<unsigned>(i), ACTUATOR_TABLE[i].name,
              ACTUATOR_TABLE[i].kind == ActuatorKind::PWM ? "true" : "false",
              static_cast<long>(get(DOMAIN_OUTPUT, i, PARAM_STATE)), static_cast<long>(get(DOMAIN_OUTPUT, i, PARAM_DUTY)));
    }

    w.add("],\"counters\":[");
    for (uint8_t i = 0; i < CONFIG_COUNTER_COUNT; i++)
    {
        const int32_t input = get(DOMAIN_COUNTER, i, PARAM_INPUT, -1);
        const char *name = (input >= 0 && input < SENSOR_COUNT) ? SENSOR_TABLE[input].name : "";
        w.add("%s{\"id\":%u,\"input\":%ld,\"input_name\":\"%s\",\"value\":%ld,\"running\":%s}", i ? "," : "",
              static_cast<unsigned>(i), static_cast<long>(input), name,
              static_cast<long>(get(DOMAIN_COUNTER, i, PARAM_VALUE)),
              get(DOMAIN_COUNTER, i, PARAM_STATE) ? "true" : "false");
    }

    w.add("],\"wifi\":{\"rssi\":%ld}}", static_cast<long>(net_rssi()));

    if (w.overflow)
    {
        out[0] = '\0';
        return 0;
    }
    return w.len;
}

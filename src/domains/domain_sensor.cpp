#include "domain_sensor.h"

#include "config/machine_config.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"
#include "modules/sensor/sensor.h"

static void print_summary(uint8_t id)
{
    if (sensor_is_analog(id))
        Console_Print(MSG_NONE, "SENSOR %u %s ANALOG STATE=%ld VALUE=%ld%s (%ld mV) LOW=%ld HIGH=%ld COUNT=%ld%s",
                      static_cast<unsigned>(id), sensor_name(id),
                      static_cast<long>(sensor_get_state(id)),
                      static_cast<long>(sensor_get_value(id)), sensor_unit(id),
                      static_cast<long>(sensor_get_mv(id)),
                      static_cast<long>(sensor_get_low(id)),
                      static_cast<long>(sensor_get_high(id)),
                      static_cast<long>(sensor_get_count(id)),
                      sensor_get_monitor(id) ? " MONITOR" : "");
    else
        Console_Print(MSG_NONE, "SENSOR %u %s DIGITAL STATE=%ld COUNT=%ld%s",
                      static_cast<unsigned>(id), sensor_name(id),
                      static_cast<long>(sensor_get_state(id)),
                      static_cast<long>(sensor_get_count(id)),
                      sensor_get_monitor(id) ? " MONITOR" : "");
}

static void save_sensor(uint8_t id)
{
    MachineConfig *cfg = machine_config_edit();
    cfg->sensor[id].low = sensor_get_low(id);
    cfg->sensor[id].high = sensor_get_high(id);
    machine_config_mark_dirty();
    machine_config_save();
}

static void handle_set(const Event &evt)
{
    bool ok;
    switch (evt.param)
    {
    case PARAM_COUNTER:
        ok = sensor_set_count(evt.id, evt.value);
        break;
    case PARAM_LOW:
        ok = sensor_set_low(evt.id, evt.value);
        break;
    case PARAM_HIGH:
        ok = sensor_set_high(evt.id, evt.value);
        break;
    default:
        Console_Print(MSG_ERR, "SENSOR: only COUNT, LOW and HIGH can be set");
        return;
    }

    if (ok)
        return;

    if ((evt.param == PARAM_LOW || evt.param == PARAM_HIGH) && !sensor_is_analog(evt.id))
        Console_Print(MSG_ERR, "SENSOR %u (%s) is digital: no thresholds",
                      static_cast<unsigned>(evt.id), sensor_name(evt.id));
    else if (evt.param == PARAM_LOW || evt.param == PARAM_HIGH)
        Console_Print(MSG_ERR, "SENSOR %u: LOW must be <= HIGH (LOW=%ld HIGH=%ld)",
                      static_cast<unsigned>(evt.id),
                      static_cast<long>(sensor_get_low(evt.id)),
                      static_cast<long>(sensor_get_high(evt.id)));
    else
        Console_Print(MSG_ERR, "SENSOR %u: invalid value %ld",
                      static_cast<unsigned>(evt.id), static_cast<long>(evt.value));
}

void machine_sensor_handle(const Event &evt)
{
    if (!sensor_valid(evt.id))
    {
        Console_Print(MSG_ERR, "SENSOR %u does not exist", static_cast<unsigned>(evt.id));
        return;
    }

    switch (evt.type)
    {
    case EVT_SET:
        handle_set(evt);
        break;
    case EVT_GET:
        print_summary(evt.id);
        break;
    case EVT_START:
        sensor_set_monitor(evt.id, true);
        print_summary(evt.id);
        break;
    case EVT_STOP:
        sensor_set_monitor(evt.id, false);
        break;
    case EVT_SAVE:
        if (sensor_is_analog(evt.id))
            save_sensor(evt.id);
        else
            Console_Print(MSG_ERR, "SENSOR %u is digital: nothing to save", static_cast<unsigned>(evt.id));
        break;
    default:
        Console_Print(MSG_ERR, "SENSOR: command not supported");
        break;
    }
}

static bool sensor_get(uint8_t id, ParamType param, int32_t *out)
{
    if (!sensor_valid(id))
        return false;

    switch (param)
    {
    case PARAM_STATE:
        *out = sensor_get_state(id);
        return true;
    case PARAM_VALUE:
        *out = sensor_get_value(id);
        return true;
    case PARAM_COUNTER:
        *out = sensor_get_count(id);
        return true;
    case PARAM_LOW:
        if (!sensor_is_analog(id))
            return false;
        *out = sensor_get_low(id);
        return true;
    case PARAM_HIGH:
        if (!sensor_is_analog(id))
            return false;
        *out = sensor_get_high(id);
        return true;
    default:
        return false;
    }
}

// Sin safe_stop: los sensores no tienen salidas.
static const DomainOps SENSOR_OPS = {machine_sensor_handle, sensor_get, nullptr};

const DomainOps *domain_sensor_ops(void)
{
    return &SENSOR_OPS;
}

void domain_sensor_init(void)
{
    const MachineConfig *cfg = machine_config_get();

    for (uint8_t id = 0; id < CONFIG_SENSOR_COUNT; id++)
    {
        if (!sensor_is_analog(id))
            continue;

        const int32_t low = cfg->sensor[id].low;
        const int32_t high = cfg->sensor[id].high;

        // Orden de aplicación que respeta LOW <= HIGH en todo momento.
        bool ok;
        if (high >= sensor_get_low(id))
            ok = sensor_set_high(id, high) && sensor_set_low(id, low);
        else
            ok = sensor_set_low(id, low) && sensor_set_high(id, high);

        if (!ok)
            Console_Print(MSG_ERR, "SENSOR %u: invalid stored thresholds", static_cast<unsigned>(id));
    }
}

#include "domain_output.h"

#include <stddef.h>
#include "config/machine_config.h"
#include "modules/console/console.h"
#include "modules/output/output.h"
#include "modules/persistence/persistence.h"

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))

typedef bool (*OutputSetter)(uint8_t id, int32_t value);

typedef struct
{
    EventType type;
    ParamType param;
    OutputSetter setter; // para SET <param> <valor>
} OutputSetEntry;

static const OutputSetEntry SET_TABLE[] = {
    {EVT_SET, PARAM_STATE, output_set_state},
    {EVT_SET, PARAM_PULSE, output_pulse},
    {EVT_SET, PARAM_TIME, output_set_time},
    {EVT_SET, PARAM_DUTY, output_set_duty},
};

static void report_failure(const Event &evt)
{
    if (output_is_pwm(evt.id) && (evt.param == PARAM_PULSE || evt.param == PARAM_TIME))
        Console_Print(MSG_ERR, "OUT %u (%s) is PWM: use DUTY or STATE",
                      static_cast<unsigned>(evt.id), output_name(evt.id));
    else
        Console_Print(MSG_ERR, "OUT %u: invalid value %ld",
                      static_cast<unsigned>(evt.id), static_cast<long>(evt.value));
}

static void save_output(uint8_t id)
{
    MachineConfig *cfg = machine_config_edit();
    cfg->out[id].time_ms = static_cast<uint16_t>(output_get_time(id));
    cfg->out[id].duty = static_cast<uint8_t>(output_get_duty(id));
    machine_config_mark_dirty();
    machine_config_save();
}

void machine_output_handle(const Event &evt)
{
    if (!output_valid(evt.id))
    {
        Console_Print(MSG_ERR, "OUT %u does not exist", static_cast<unsigned>(evt.id));
        return;
    }

    for (size_t i = 0; i < ARRAY_SIZE(SET_TABLE); i++)
    {
        if (SET_TABLE[i].type == evt.type && SET_TABLE[i].param == evt.param)
        {
            if (!SET_TABLE[i].setter(evt.id, evt.value))
                report_failure(evt);
            return;
        }
    }

    if (evt.param == PARAM_UNKNOW)
    {
        switch (evt.type)
        {
        case EVT_START:
            output_start(evt.id);
            return;
        case EVT_STOP:
            output_stop(evt.id);
            return;
        case EVT_SAVE:
            save_output(evt.id);
            return;
        case EVT_GET:
            Console_Print(MSG_NONE, "OUT %u %s %s STATE=%ld TIME=%ld DUTY=%ld",
                          static_cast<unsigned>(evt.id), output_name(evt.id),
                          output_is_pwm(evt.id) ? "PWM" : "DIGITAL",
                          static_cast<long>(output_get_state(evt.id)),
                          static_cast<long>(output_get_time(evt.id)),
                          static_cast<long>(output_get_duty(evt.id)));
            return;
        default:
            break;
        }
    }

    Console_Print(MSG_ERR, "OUT: command not supported (type=%d param=%d)", evt.type, evt.param);
}

static bool output_get(uint8_t id, ParamType param, int32_t *out)
{
    int32_t value;
    switch (param)
    {
    case PARAM_STATE:
        value = output_get_state(id);
        break;
    case PARAM_TIME:
        value = output_get_time(id);
        break;
    case PARAM_DUTY:
        value = output_get_duty(id);
        break;
    default:
        return false;
    }

    if (value < 0)
        return false;
    *out = value;
    return true;
}

static void output_safe_stop(void)
{
    output_all_off();
}

static const DomainOps OUTPUT_OPS = {machine_output_handle, output_get, output_safe_stop};

const DomainOps *domain_output_ops(void)
{
    return &OUTPUT_OPS;
}

void domain_output_init(void)
{
    const MachineConfig *cfg = machine_config_get();

    for (uint8_t id = 0; id < CONFIG_OUTPUT_COUNT; id++)
    {
        // TIME no aplica a PWM; el nivel (DUTY) sí.
        if (!output_is_pwm(id))
            output_set_time(id, cfg->out[id].time_ms);
        if (!output_set_duty(id, cfg->out[id].duty))
            Console_Print(MSG_ERR, "OUT %u: invalid stored config", static_cast<unsigned>(id));
    }
}

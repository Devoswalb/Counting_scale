#include "domain_counter.h"

#include "config/machine_config.h"
#include "modules/console/console.h"
#include "modules/counter/counter.h"
#include "modules/persistence/persistence.h"
#include "modules/sensor/sensor.h"

static_assert(CONFIG_COUNTER_COUNT == COUNTER_COUNT, "CONFIG_COUNTER_COUNT debe coincidir con COUNTER_COUNT");

static const char *input_name(int8_t input)
{
    return input == COUNTER_NO_INPUT ? "none" : sensor_name(static_cast<uint8_t>(input));
}

static void print_counter(uint8_t id)
{
    const int8_t input = counter_input(id);
    Console_Print(MSG_OUT, "COUNTER %u INPUT=%d (%s) VALUE=%ld %s", static_cast<unsigned>(id),
                  static_cast<int>(input), input_name(input), static_cast<long>(counter_value(id)),
                  counter_running(id) ? "RUNNING" : "PAUSED");
}

static void handle_set(const Event &evt)
{
    const uint8_t id = evt.id;
    switch (evt.param)
    {
    case PARAM_INPUT:
        if (!counter_assign(id, static_cast<int8_t>(evt.value)))
        {
            Console_Print(MSG_ERR, "COUNTER %u: input %ld does not exist", static_cast<unsigned>(id),
                          static_cast<long>(evt.value));
            return;
        }
        machine_config_edit()->counter.input[id] = static_cast<int8_t>(evt.value);
        print_counter(id);
        break;
    case PARAM_VALUE:
        if (!counter_set_value(id, evt.value))
        {
            Console_Print(MSG_ERR, "COUNTER %u: invalid value %ld", static_cast<unsigned>(id),
                          static_cast<long>(evt.value));
            return;
        }
        print_counter(id);
        break;
    case PARAM_STATE:
        Console_Print(MSG_ERR, "COUNTER: STATE is read-only (use START / STOP)");
        break;
    default:
        Console_Print(MSG_ERR, "Usage: SET COUNTER <n> INPUT <sensor|-1> | VALUE <v>");
        break;
    }
}

void machine_counter_handle(const Event &evt)
{
    const uint8_t id = evt.id;
    if (!counter_valid(id))
        return;

    switch (evt.type)
    {
    case EVT_GET:
        print_counter(id); // GET COUNTER n VALUE|INPUT|STATE lo responde el núcleo
        break;
    case EVT_SET:
        handle_set(evt);
        break;
    case EVT_START:
        counter_set_running(id, true);
        break;
    case EVT_STOP:
        counter_set_running(id, false);
        break;
    case EVT_SAVE:
        machine_config_mark_dirty();
        machine_config_save();
        break;
    default:
        Console_Print(MSG_ERR, "COUNTER: command not supported");
        break;
    }
}

static bool counter_get(uint8_t id, ParamType param, int32_t *out)
{
    if (!counter_valid(id))
        return false;
    switch (param)
    {
    case PARAM_VALUE:
        *out = counter_value(id);
        return true;
    case PARAM_INPUT:
        *out = counter_input(id);
        return true;
    case PARAM_STATE:
        *out = counter_running(id) ? 1 : 0;
        return true;
    default:
        return false;
    }
}

static const DomainOps COUNTER_OPS = {machine_counter_handle, counter_get, nullptr};

const DomainOps *domain_counter_ops(void)
{
    return &COUNTER_OPS;
}

void domain_counter_init(void)
{
    counter_init();
    CounterConfig &cfg = machine_config_edit()->counter;
    for (uint8_t i = 0; i < COUNTER_COUNT; i++)
    {
        if (!counter_assign(i, cfg.input[i]))
        {
            Console_Print(MSG_ERR, "COUNTER %u: stored input %d does not exist, none", static_cast<unsigned>(i),
                          static_cast<int>(cfg.input[i]));
            cfg.input[i] = COUNTER_NO_INPUT;
        }
    }
}

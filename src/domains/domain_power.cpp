#include "domain_power.h"

#include "config/machine_config.h"
#include "modules/packing/packing.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"
#include "modules/power/power.h"

static void print_all(void)
{
    Console_Print(MSG_OUT, "POWER TIME=%u IDLE=%lu", static_cast<unsigned>(machine_config_get()->power.auto_off_min),
                  static_cast<unsigned long>(power_idle_s()));
}

static void set_time(int32_t minutes)
{
    if (minutes < 0 || minutes > POWER_AUTO_OFF_MAX_MIN)
    {
        Console_Print(MSG_ERR, "POWER: TIME must be 0..%u min (0 = off)", static_cast<unsigned>(POWER_AUTO_OFF_MAX_MIN));
        return;
    }
    machine_config_edit()->power.auto_off_min = static_cast<uint16_t>(minutes);
    machine_config_mark_dirty();
    machine_config_save();
    power_note_activity(); // la cuenta empieza de nuevo con el valor nuevo
    Console_Print(MSG_OUT, "POWER 0 TIME=%ld", static_cast<long>(minutes));
}

void machine_power_handle(const Event &evt)
{
    switch (evt.type)
    {
    case EVT_STOP:
        if (packing_busy())
            Console_Print(MSG_ERR, "POWER: counting open, finish it first (STOP PACK 0, then SET PACK 0 LOT <n> | -1)");
        else
            power_shutdown();
        break;
    case EVT_SET:
        if (evt.param == PARAM_TIME)
            set_time(evt.value);
        else
            Console_Print(MSG_ERR, "Usage: SET POWER 0 TIME <min>");
        break;
    case EVT_GET:
        // GET POWER 0 TIME lo responde el núcleo mediante power_get.
        print_all();
        break;
    default:
        Console_Print(MSG_ERR, "POWER: command not supported");
        break;
    }
}

static bool power_get(uint8_t id, ParamType param, int32_t *out)
{
    if (id != 0 || param != PARAM_TIME)
        return false;
    *out = machine_config_get()->power.auto_off_min;
    return true;
}

static const DomainOps POWER_OPS = {machine_power_handle, power_get, nullptr};

const DomainOps *domain_power_ops(void)
{
    return &POWER_OPS;
}

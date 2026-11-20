#include "domain_console.h"

#include "config/machine_config.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"

static void print_level(void)
{
    const ConsoleLevel level = Console_GetLevel();
    Console_Print(MSG_OUT, "CONSOLE LEVEL=%u (%s)", static_cast<unsigned>(level), Console_LevelName(level));
}

void machine_console_handle(const Event &evt)
{
    switch (evt.type)
    {
    case EVT_SET:
        if (evt.param != PARAM_LEVEL || evt.value < CONSOLE_SILENT || evt.value >= CONSOLE_LEVEL_COUNT)
        {
            Console_Print(MSG_ERR, "Usage: SET CONSOLE 0 LEVEL 0..3");
            return;
        }
        Console_SetLevel(static_cast<ConsoleLevel>(evt.value));
        print_level();
        break;

    case EVT_GET:
        print_level();
        break;

    case EVT_SAVE:
        machine_config_edit()->console.level = static_cast<uint8_t>(Console_GetLevel());
        machine_config_mark_dirty();
        machine_config_save();
        break;

    default:
        Console_Print(MSG_ERR, "CONSOLE: command not supported");
        break;
    }
}

static bool console_get(uint8_t id, ParamType param, int32_t *out)
{
    if (id != 0 || param != PARAM_LEVEL)
        return false;
    *out = Console_GetLevel();
    return true;
}

static const DomainOps CONSOLE_OPS = {machine_console_handle, console_get, nullptr};

const DomainOps *domain_console_ops(void)
{
    return &CONSOLE_OPS;
}

void domain_console_init(void)
{
    const uint8_t stored = machine_config_get()->console.level;
    if (stored < CONSOLE_LEVEL_COUNT)
        Console_SetLevel(static_cast<ConsoleLevel>(stored));
    else
        Console_Print(MSG_ERR, "CONSOLE: invalid stored level %u", static_cast<unsigned>(stored));
}

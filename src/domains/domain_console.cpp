#include "domain_console.h"

#include "config/machine_config.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"
#include "modules/net/telnet_console.h"
#include "lib/utils/utils.h"
#include <string.h>

static void print_level(void)
{
    const ConsoleLevel level = Console_GetLevel();
    Console_Print(MSG_OUT, "CONSOLE LEVEL=%u (%s) NET=%s", static_cast<unsigned>(level), Console_LevelName(level),
                  telnet_enabled() ? "enabled" : "disabled (no PASS)");
}

// Contraseña de la consola por red: 8..32 caracteres ASCII, o "" para desactivarla.
static bool valid_pass(const char *text)
{
    const size_t len = strlen(text);
    if (len == 0)
        return true;
    if (len < 8 || len > CONFIG_CONSOLE_PASS_LEN - 1)
        return false;
    for (const char *c = text; *c; c++)
        if (*c <= 32 || *c > 126)
            return false;
    return true;
}

static void set_pass(const char *text)
{
    if (!valid_pass(text))
    {
        Console_Print(MSG_ERR, "CONSOLE: PASS must be 8..%u ASCII characters without spaces (\"\" = disable)",
                      static_cast<unsigned>(CONFIG_CONSOLE_PASS_LEN - 1));
        return;
    }
    char *pass = machine_config_edit()->console.net_pass;
    utils_strcopy_safe(pass, text, CONFIG_CONSOLE_PASS_LEN);
    telnet_set_password(pass);
    Console_Print(MSG_OUT, "CONSOLE PASS %s (SAVE CONSOLE 0 to keep it)",
                  pass[0] ? "set: network console enabled" : "cleared: network console disabled");
}

void machine_console_handle(const Event &evt)
{
    switch (evt.type)
    {
    case EVT_SET:
        if (evt.param == PARAM_PASS)
        {
            set_pass(evt.val_string);
            return;
        }
        if (evt.param != PARAM_LEVEL || evt.value < CONSOLE_SILENT || evt.value >= CONSOLE_LEVEL_COUNT)
        {
            Console_Print(MSG_ERR, "Usage: SET CONSOLE 0 LEVEL 0..3 | PASS \"network password\"");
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

    char *pass = machine_config_edit()->console.net_pass;
    pass[CONFIG_CONSOLE_PASS_LEN - 1] = '\0';
    if (!valid_pass(pass))
    {
        Console_Print(MSG_ERR, "CONSOLE: invalid stored PASS, network console disabled");
        pass[0] = '\0';
    }
    telnet_set_password(pass);
}

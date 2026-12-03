#include "domain_splash.h"

#include <string.h>

#include "config/machine_config.h"
#include "lib/utils/utils.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"
#include "modules/ui/splash.h"

static_assert(CONFIG_SPLASH_TEXT_LEN == SPLASH_TEXT_MAX + 1,
              "CONFIG_SPLASH_TEXT_LEN debe coincidir con SPLASH_TEXT_MAX");

static void apply(void)
{
    const SplashConfig &s = machine_config_get()->splash;
    splash_configure(s.line1, s.line2, s.time_ms);
}

// La LCD solo muestra ASCII imprimible (sin tildes ni eñes).
static bool valid_text(const char *text)
{
    if (strlen(text) > SPLASH_TEXT_MAX)
        return false;
    for (const char *c = text; *c; c++)
        if (*c < 32 || *c > 126)
            return false;
    return true;
}

static void print_line(uint8_t line, const char *text)
{
    Console_Print(MSG_OUT, "SPLASH 0 LINE%u=\"%s\"", static_cast<unsigned>(line), text);
}

static void print_all(void)
{
    const SplashConfig &s = machine_config_get()->splash;
    Console_Print(MSG_OUT, "SPLASH LINE1=\"%s\" LINE2=\"%s\" TIME=%u",
                  s.line1, s.line2, static_cast<unsigned>(s.time_ms));
}

static void save(void)
{
    machine_config_mark_dirty();
    machine_config_save();
    apply();
}

static void set_line(uint8_t line, const char *text)
{
    if (!valid_text(text))
    {
        Console_Print(MSG_ERR, "SPLASH: LINE%u must be 0..%u ASCII characters",
                      static_cast<unsigned>(line), static_cast<unsigned>(SPLASH_TEXT_MAX));
        return;
    }
    SplashConfig &s = machine_config_edit()->splash;
    char *dst = line == 1 ? s.line1 : s.line2;
    utils_strcopy_safe(dst, text, CONFIG_SPLASH_TEXT_LEN);
    save();
    print_line(line, dst);
}

static void set_time(int32_t ms)
{
    if (ms < 0 || ms > SPLASH_MAX_TIME_MS)
    {
        Console_Print(MSG_ERR, "SPLASH: TIME must be 0..%u ms", static_cast<unsigned>(SPLASH_MAX_TIME_MS));
        return;
    }
    machine_config_edit()->splash.time_ms = static_cast<uint16_t>(ms);
    save();
    Console_Print(MSG_OUT, "SPLASH 0 TIME=%ld", static_cast<long>(ms));
}

void machine_splash_handle(const Event &evt)
{
    switch (evt.type)
    {
    case EVT_SET:
        if (evt.param == PARAM_LINE1)
            set_line(1, evt.val_string);
        else if (evt.param == PARAM_LINE2)
            set_line(2, evt.val_string);
        else if (evt.param == PARAM_TIME)
            set_time(evt.value);
        else
            Console_Print(MSG_ERR, "Usage: SET SPLASH 0 LINE1|LINE2 \"text\" | TIME <ms>");
        break;

    case EVT_GET:
        // GET SPLASH 0 TIME lo responde el núcleo mediante splash_get.
        if (evt.param == PARAM_LINE1)
            print_line(1, machine_config_get()->splash.line1);
        else if (evt.param == PARAM_LINE2)
            print_line(2, machine_config_get()->splash.line2);
        else
            print_all();
        break;

    default:
        Console_Print(MSG_ERR, "SPLASH: command not supported");
        break;
    }
}

static bool splash_get(uint8_t id, ParamType param, int32_t *out)
{
    if (id != 0 || param != PARAM_TIME)
        return false;
    *out = machine_config_get()->splash.time_ms;
    return true;
}

static const DomainOps SPLASH_OPS = {machine_splash_handle, splash_get, nullptr};

const DomainOps *domain_splash_ops(void)
{
    return &SPLASH_OPS;
}

void domain_splash_init(void)
{
    // Un valor guardado inválido se corrige en RAM (no se reescribe la NVS).
    SplashConfig &s = machine_config_edit()->splash;
    s.line1[CONFIG_SPLASH_TEXT_LEN - 1] = '\0';
    s.line2[CONFIG_SPLASH_TEXT_LEN - 1] = '\0';
    if (!valid_text(s.line1) || !valid_text(s.line2) || s.time_ms > SPLASH_MAX_TIME_MS)
    {
        Console_Print(MSG_ERR, "SPLASH: invalid stored config, defaults");
        config_defaults_splash(machine_config_edit());
    }
    apply();
}

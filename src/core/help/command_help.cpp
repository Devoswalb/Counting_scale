#include "command_help.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "core/model/bitmask.h"
#include "core/model/domain_capabilities.h"
#include "core/model/event_types.h"
#include "core/model/names.h"
#include "core/model/param_types.h"
#include "modules/console/console.h"

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))

// Palabras de los comandos, en el orden en que se listan.
static const struct
{
    EventType type;
    const char *word;
} CMD_WORDS[] = {
    {EVT_START, "START"}, {EVT_STOP, "STOP"}, {EVT_SET, "SET"}, {EVT_GET, "GET"}, {EVT_SAVE, "SAVE"},
};

//------------------------------------------------------------
// Textos por dominio (el resto sale de la tabla de capacidades)
//------------------------------------------------------------

static const char *const LED_EXAMPLES[] = {
    "SET LED 0 TIME 500     blink period ms",
    "SET LED 0 DUTY 50      on time %",
    "START LED 0 / STOP LED 0",
    "SET LED 0 STATE 2      0=off 1=warning 2=error",
    "SAVE LED 0             store TIME and DUTY",
    nullptr,
};

static const char *const MOTOR_EXAMPLES[] = {
    "SET MOTOR 0 SPEED 800  steps/s",
    "SET MOTOR 0 ACCEL 2000 steps/s2",
    "SET MOTOR 0 MOVE 200   relative steps",
    "SET MOTOR 0 POS 0      absolute position",
    "SET MOTOR 0 RUN -1     continuous, RUN 0 stops",
    "SET MOTOR 0 HOME -1    seek limit switch, POS=0",
    "SET MOTOR 0 ORIGIN 0   set position, no motion",
    "GET MOTOR 0            summary",
    "SAVE MOTOR 0           store SPEED, ACCEL, HOME dir",
    nullptr,
};

static const char *const SENSOR_EXAMPLES[] = {
    "GET SENSOR 2           summary",
    "GET SENSOR 2 VALUE",
    "START SENSOR 2         report changes (STOP ends)",
    "SET SENSOR 0 COUNT 0   reset counter",
    "SET SENSOR 2 LOW 40    analog thresholds (LOW/HIGH)",
    "SAVE SENSOR 2          store thresholds",
    nullptr,
};

static const char *const OUTPUT_EXAMPLES[] = {
    "SET OUT 0 STATE 1      on (0 = off)",
    "SET OUT 0 PULSE 200    pulse ms (digital)",
    "SET OUT 0 TIME 500     blink period (digital)",
    "SET OUT 0 DUTY 50      blink % / PWM level",
    "START OUT 0 / STOP OUT 0",
    "GET OUT 0              summary",
    "SAVE OUT 0             store TIME and DUTY",
    nullptr,
};

static const char *const CLOCK_EXAMPLES[] = {
    "GET CLOCK 0",
    "SET CLOCK 0 \"2026-11-19 10:30\"",
    "SET CLOCK 0 2026-11-19 / SET CLOCK 0 10:30:00",
    "SET CLOCK 0 HOUR 10",
    nullptr,
};

static const char *const CUSTOM_EXAMPLES[] = {
    "SAVE CUSTOM 3 \"Linea A\"  text, 16 chars max",
    "GET CUSTOM 3",
    nullptr,
};

static const char *const CONSOLE_EXAMPLES[] = {
    "SET CONSOLE 0 LEVEL 3  0=silent 1=errors 2=log 3=debug",
    "GET CONSOLE 0",
    "SAVE CONSOLE 0         keep level after reboot",
    nullptr,
};

static const char *const SPLASH_EXAMPLES[] = {
    "SET SPLASH 0 LINE1 \"Linea A\"  20 chars max",
    "SET SPLASH 0 LINE2 \"\"       empty line",
    "SET SPLASH 0 TIME 3000   ms, 0 = no splash",
    "GET SPLASH 0",
    "Saved at once, shown at next boot",
    nullptr,
};

typedef struct
{
    DomainType domain;
    const char *summary;
    uint32_t read_only_params; // parámetros que solo admiten GET
    const char *const *examples;
} DomainHelp;

// Orden en que aparecen en HELP. MENU (teclas del encoder) y SYSTEM no se listan.
static const DomainHelp DOMAIN_HELP[] = {
    {DOMAIN_MOTOR, "stepper motors (A4988)", BIT32(PARAM_STATE), MOTOR_EXAMPLES},
    {DOMAIN_SENSOR, "inputs", BIT32(PARAM_STATE) | BIT32(PARAM_VALUE), SENSOR_EXAMPLES},
    {DOMAIN_OUTPUT, "actuators", 0, OUTPUT_EXAMPLES},
    {DOMAIN_LED, "LEDs (test)", 0, LED_EXAMPLES},
    {DOMAIN_CLOCK, "real-time clock", 0, CLOCK_EXAMPLES},
    {DOMAIN_CUSTOM, "text slots", 0, CUSTOM_EXAMPLES},
    {DOMAIN_CONSOLE, "console messages", 0, CONSOLE_EXAMPLES},
    {DOMAIN_SPLASH, "boot screen (LCD)", 0, SPLASH_EXAMPLES},
};

//------------------------------------------------------------
// Formato
//------------------------------------------------------------

static void format_ids(const DomainCapabilities *caps, char *out, size_t size)
{
    if (caps->id_range.min == caps->id_range.max)
        snprintf(out, size, "%u", static_cast<unsigned>(caps->id_range.min));
    else
        snprintf(out, size, "%u..%u", static_cast<unsigned>(caps->id_range.min),
                 static_cast<unsigned>(caps->id_range.max));
}

static void format_cmds(const DomainCapabilities *caps, char *out, size_t size)
{
    size_t used = 0;
    out[0] = '\0';
    for (size_t i = 0; i < ARRAY_SIZE(CMD_WORDS); i++)
    {
        if (!(caps->supported_cmds_mask & BIT32(CMD_WORDS[i].type)))
            continue;
        const int n = snprintf(out + used, size - used, "%s%s", used ? " " : "", CMD_WORDS[i].word);
        if (n < 0 || static_cast<size_t>(n) >= size - used)
            break;
        used += static_cast<size_t>(n);
    }
}

static const DomainHelp *find_help(DomainType domain)
{
    for (size_t i = 0; i < ARRAY_SIZE(DOMAIN_HELP); i++)
        if (DOMAIN_HELP[i].domain == domain)
            return &DOMAIN_HELP[i];
    return nullptr;
}

//------------------------------------------------------------
// Salidas
//------------------------------------------------------------

static void print_overview(void)
{
    Console_Print(MSG_OUT, "Syntax: CMD DOMAIN id [PARAM] [value]  (any case)");
    Console_Print(MSG_OUT, "  GET          machine status");
    Console_Print(MSG_OUT, "  START | STOP machine run / stop everything");
    Console_Print(MSG_OUT, "  RESET        rearm after FAULT or E-STOP");
    Console_Print(MSG_OUT, "  HELP [DOMAIN] this help / details of one domain");
    Console_Print(MSG_OUT, "  FACTORY [DOMAIN] defaults + restart (repeat to confirm)");

    for (size_t i = 0; i < ARRAY_SIZE(DOMAIN_HELP); i++)
    {
        const DomainHelp &h = DOMAIN_HELP[i];
        const DomainCapabilities *caps = get_domain_capabilities(h.domain);
        if (!caps)
            continue;
        char ids[12], cmds[32];
        format_ids(caps, ids, sizeof(ids));
        format_cmds(caps, cmds, sizeof(cmds));
        Console_Print(MSG_OUT, "  %-7s %-6s %-24s %s", domain_toString(h.domain), ids, cmds, h.summary);
    }
    Console_Print(MSG_OUT, "Example: HELP MOTOR");
}

static void print_domain(DomainType domain)
{
    const DomainHelp *h = find_help(domain);
    const DomainCapabilities *caps = get_domain_capabilities(domain);
    if (!h || !caps)
    {
        Console_Print(MSG_ERR, "No help for %s", domain_toString(domain));
        return;
    }

    char ids[12], cmds[32];
    format_ids(caps, ids, sizeof(ids));
    format_cmds(caps, cmds, sizeof(cmds));
    Console_Print(MSG_OUT, "%s %s: %s", domain_toString(domain), ids, h->summary);
    Console_Print(MSG_OUT, "  commands: %s", cmds);

    bool header = false;
    for (uint8_t p = PARAM_UNKNOW + 1; p < PARAM_COUNT; p++)
    {
        if (!(caps->supported_params_mask & BIT32(p)))
            continue;
        if (!header)
        {
            Console_Print(MSG_OUT, "  params:");
            header = true;
        }
        const ParamRange &r = caps->param_ranges[p];
        const char *access = (h->read_only_params & BIT32(p)) ? " (read-only)" : "";
        if (r.has_range)
            Console_Print(MSG_OUT, "    %-7s %ld..%ld%s", param_toString(static_cast<ParamType>(p)),
                          static_cast<long>(r.min), static_cast<long>(r.max), access);
        else // sin rango numérico: parámetros de texto
            Console_Print(MSG_OUT, "    %-7s \"text\"%s", param_toString(static_cast<ParamType>(p)), access);
    }

    Console_Print(MSG_OUT, "  examples:");
    for (const char *const *line = h->examples; *line; line++)
        Console_Print(MSG_OUT, "    %s", *line);
}

void command_help_print(DomainType domain)
{
    if (domain == DOMAIN_SYSTEM)
        print_overview();
    else
        print_domain(domain);
}

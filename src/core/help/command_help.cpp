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

// Comandos de dominio, en el orden en que se listan.
static const EventType LISTED_CMDS[] = {EVT_START, EVT_STOP, EVT_SET, EVT_GET, EVT_SAVE};

//------------------------------------------------------------
// Textos por dominio (el resto sale de la tabla de capacidades)
//------------------------------------------------------------

static const char *const SENSOR_EXAMPLES[] = {
    "GET SENSOR 2           summary",
    "GET SENSOR 2 VALUE",
    "START SENSOR 2         report changes (STOP ends)",
    "SET SENSOR 0 COUNT 0   reset counter",
    "SET SENSOR 2 LOW 40    analog thresholds (LOW/HIGH)",
    nullptr,
};

static const char *const OUTPUT_EXAMPLES[] = {
    "SET OUT 0 STATE 1      on (0 = off)",
    "SET OUT 0 PULSE 200    pulse ms (digital)",
    "SET OUT 0 TIME 500     blink period (digital)",
    "SET OUT 0 DUTY 50      blink % / PWM level",
    "START OUT 0 / STOP OUT 0",
    "GET OUT 0              summary",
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
    "SET CONSOLE 0 PASS \"secret12\"  network console (telnet, port 23)",
    "SET CONSOLE 0 PASS \"\"   disable network console",
    "GET CONSOLE 0",
    nullptr,
};

static const char *const SPLASH_EXAMPLES[] = {
    "SET SPLASH 0 LINE1 \"Linea A\"  20 chars max",
    "SET SPLASH 0 LINE2 \"\"       empty line",
    "SET SPLASH 0 TIME 3000   ms, 0 = no splash",
    "GET SPLASH 0",
    nullptr,
};

static const char *const RECIPE_EXAMPLES[] = {
    "SET RECIPE 0 ADD \"SET OUT 0 STATE 1\"",
    "SET RECIPE 0 ADD \"WAIT 500\"     ms",
    "SET RECIPE 0 ADD \"WAIT SENSOR 0 1\"",
    "SET RECIPE 0 STEP 2 \"WAIT 800\"  replace",
    "SET RECIPE 0 INSERT 1 \"...\"     insert",
    "SET RECIPE 0 DELETE 3     (0 = all)",
    "SET RECIPE 0 CYCLES 10    (0 = endless)",
    "GET RECIPE 0             list the steps",
    "START RECIPE 0 / STOP RECIPE 0",
    nullptr,
};

static const char *const WIFI_EXAMPLES[] = {
    "SET WIFI 0 SSID \"Planta\"",
    "SET WIFI 0 PASS \"clave\"   \"\" = open",
    "START WIFI 0             connect",
    "GET WIFI 0               IP, signal, dashboard",
    "STOP WIFI 0              disconnect",
    nullptr,
};

static const char *const SCALE_EXAMPLES[] = {
    "GET SCALE 0              net weight, stable, source",
    "SET SCALE 0 TARE 1       zero the current reading",
    "SET SCALE 0 CAL 200      calibrate with 200 g (tare empty first)",
    "GET SCALE 0 RAW          ADC counts",
    "SET SCALE 0 ADD 12000    simulator: put 12 g on the plate",
    nullptr,
};

static const char *const SAMPLE_EXAMPLES[] = {
    "SET SAMPLE 0 TARGET 30   pieces per package",
    "START SAMPLE 0           place pieces one by one",
    "SET SAMPLE 0 ACCEPT 1    answer: count (0 = discard)",
    "STOP SAMPLE 0            finish (min 20 pieces)",
    "GET SAMPLE 0             mean, CV, certainty, max",
    "SET SAMPLE 0 RSHORT 1000 short risk, ppm (1/1000)",
    "SET SAMPLE 0 HIGH 150    ask above 150 % of the median",
    nullptr,
};

static const char *const PACK_EXAMPLES[] = {
    "START PACK 0             count packages (after a sampling)",
    "SET PACK 0 TARE 1        tare with the empty bag",
    "SET PACK 0 KREAL 30      hand count of the package to verify",
    "SET PACK 0 VERIFY 100    verify 1 in 100 packages",
    "GET PACK 0               last weighing and summary",
    "STOP PACK 0              finish",
    nullptr,
};

static const char *const POWER_EXAMPLES[] = {
    "STOP POWER 0             shut down (encoder button powers on)",
    "SET POWER 0 TIME 15      auto power-off after 15 min idle (0 = off)",
    "GET POWER 0              auto power-off and idle time",
    nullptr,
};

static const char *const BULK_EXAMPLES[] = {
    "START BULK 0             count small pieces in bulk",
    "SET BULK 0 TARE 1        tare with the empty tray",
    "SET BULK 0 PIECES 30     the 30 pieces on the tray are the sample",
    "SET BULK 0 TARGET 5000   warn when 5000 are surely there (0 = off)",
    "SET BULK 0 CV 20         assumed piece CV, tenths of % (2.0 %)",
    "GET BULK 0               estimate, margin and sample",
    "STOP BULK 0              finish",
    nullptr,
};

static const char *const LOG_EXAMPLES[] = {
    "GET LOG 1                piece rows (0 sessions, 2 packages)",
    "SET LOG 1 DELETE 1       delete the table (download it first)",
    "web: /datos/piezas.csv   download as CSV",
    nullptr,
};

static const char *const COUNTER_EXAMPLES[] = {
    "SET COUNTER 0 INPUT 1    count SENSOR 1 (-1 = none)",
    "GET COUNTER 0            input, count, running",
    "SET COUNTER 0 VALUE 0    clear",
    "STOP COUNTER 0 / START COUNTER 0   pause / resume",
    nullptr,
};

typedef struct
{
    DomainType domain;
    const char *summary;
    uint64_t read_only_params; // parámetros que solo admiten GET (BIT64)
    const char *const *examples;
    const char *save;          // cómo se conserva tras reiniciar
} DomainHelp;

// Orden en que aparecen en HELP. MENU (teclas del encoder) y SYSTEM no se listan.
static const DomainHelp DOMAIN_HELP[] = {
    {DOMAIN_SENSOR, "inputs", BIT64(PARAM_STATE) | BIT64(PARAM_VALUE), SENSOR_EXAMPLES,
     "SAVE SENSOR <id>   stores LOW / HIGH (analog)"},
    {DOMAIN_OUTPUT, "actuators", 0, OUTPUT_EXAMPLES,
     "SAVE OUT <id>      stores TIME and DUTY"},
    {DOMAIN_CLOCK, "real-time clock", 0, CLOCK_EXAMPLES,
     "no SAVE: the RTC keeps the time"},
    {DOMAIN_CUSTOM, "text slots", 0, CUSTOM_EXAMPLES,
     "SAVE CUSTOM <id> \"text\" writes it directly"},
    {DOMAIN_CONSOLE, "console messages", 0, CONSOLE_EXAMPLES,
     "SAVE CONSOLE 0     stores LEVEL and PASS"},
    {DOMAIN_SPLASH, "boot screen (LCD)", 0, SPLASH_EXAMPLES,
     "no SAVE: each SET is saved at once"},
    {DOMAIN_RECIPE, "step sequences", BIT64(PARAM_STATE), RECIPE_EXAMPLES,
     "SAVE RECIPE <id>   stores steps and CYCLES"},
    {DOMAIN_WIFI, "network + web dashboard", BIT64(PARAM_STATE), WIFI_EXAMPLES,
     "SAVE WIFI 0        stores SSID, PASS and AUTO (connect at boot)"},
    {DOMAIN_COUNTER, "input counters (not saved)", BIT64(PARAM_STATE), COUNTER_EXAMPLES,
     "SAVE COUNTER <id>  stores INPUT; the count restarts at 0"},
    {DOMAIN_SCALE, "load cell scale", BIT64(PARAM_STATE) | BIT64(PARAM_VALUE) | BIT64(PARAM_RAW), SCALE_EXAMPLES,
     "SAVE SCALE 0       stores the calibration (FACTOR and zero)"},
    {DOMAIN_PACK, "package counting", BIT64(PARAM_STATE) | BIT64(PARAM_COUNTER), PACK_EXAMPLES,
     "SAVE PACK 0        stores VERIFY, VBOOST and VSPAN"},
    {DOMAIN_BULK, "bulk counting (small pieces)", BIT64(PARAM_STATE) | BIT64(PARAM_VALUE) | BIT64(PARAM_COUNTER), BULK_EXAMPLES,
     "SAVE BULK 0        stores PIECES, CV, NOISE and TARGET"},
    {DOMAIN_POWER, "power-off", 0, POWER_EXAMPLES,
     "no SAVE: TIME is saved at once"},
    {DOMAIN_LOG, "field log tables", BIT64(PARAM_STATE) | BIT64(PARAM_VALUE) | BIT64(PARAM_COUNTER), LOG_EXAMPLES,
     "written to flash as they happen"},
    {DOMAIN_SAMPLE, "piece sampling", BIT64(PARAM_STATE) | BIT64(PARAM_COUNTER), SAMPLE_EXAMPLES,
     "SAVE SAMPLE 0      stores TARGET, risks, BAGSD and LOW / HIGH / DOUBLE"},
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
    for (EventType cmd : LISTED_CMDS)
    {
        if (!(caps->supported_cmds_mask & BIT32(cmd)))
            continue;
        const int n = snprintf(out + used, size - used, "%s%s", used ? " " : "", command_toString(cmd));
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
    Console_Print(MSG_OUT, "SET applies now; SAVE <DOMAIN> <id> keeps it after reboot");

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
    Console_Print(MSG_OUT, "Example: HELP SENSOR");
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
        if (!(caps->supported_params_mask & BIT64(p)))
            continue;
        if (!header)
        {
            Console_Print(MSG_OUT, "  params:");
            header = true;
        }
        const ParamRange &r = caps->param_ranges[p];
        const char *access = (h->read_only_params & BIT64(p)) ? " (read-only)" : "";
        if (r.has_range)
            Console_Print(MSG_OUT, "    %-7s %ld..%ld%s", param_toString(static_cast<ParamType>(p)),
                          static_cast<long>(r.min), static_cast<long>(r.max), access);
        else // sin rango numérico: parámetros de texto
            Console_Print(MSG_OUT, "    %-7s \"text\"%s", param_toString(static_cast<ParamType>(p)), access);
    }

    Console_Print(MSG_OUT, "  examples:");
    for (const char *const *line = h->examples; *line; line++)
        Console_Print(MSG_OUT, "    %s", *line);

    // Sin SAVE, los cambios de SET se pierden al reiniciar.
    Console_Print(MSG_OUT, "  keep after reboot:");
    Console_Print(MSG_OUT, "    %s", h->save);
}

void command_help_print(DomainType domain)
{
    if (domain == DOMAIN_SYSTEM)
        print_overview();
    else
        print_domain(domain);
}

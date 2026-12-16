#include "names.h"

static const char *const DOMAIN_NAMES[] = {
    "UNKNOWN", "MOTOR", "SENSOR", "CUSTOM", "MENU", "SYSTEM", "CLOCK", "OUT", "CONSOLE", "SPLASH", "RECIPE", "WIFI", "COUNTER", "SCALE", "SAMPLE", "LOG", "PACK", "BULK", "POWER"};

static const char *const PARAM_NAMES[] = {
    "UNKNOWN", "STATE", "SPEED", "DUTY", "TIME",
    "YEAR", "MONTH", "DAY", "HOUR", "MINUTE", "SECOND", "PULSE",
    "VALUE", "COUNT", "LOW", "HIGH",
    "ACCEL", "POS", "MOVE", "RUN", "HOME", "ORIGIN",
    "LEVEL", "LINE1", "LINE2",
    "ADD", "STEP", "INSERT", "DELETE", "CYCLES",
    "SSID", "PASS",
    "INPUT",
    "TARGET", "TARE", "RSHORT", "ROVER", "BAGSD", "ACCEPT",
    "DOUBLE", "CAL", "FACTOR", "RAW",
    "VERIFY", "VBOOST", "VSPAN", "KREAL",
    "PIECES", "CV", "NOISE", "SCAN", "LOT"};

static_assert(sizeof(DOMAIN_NAMES) / sizeof(DOMAIN_NAMES[0]) == DOMAIN_COUNT,
              "DOMAIN_NAMES debe tener un nombre por cada DomainType");
static_assert(sizeof(PARAM_NAMES) / sizeof(PARAM_NAMES[0]) == PARAM_COUNT,
              "PARAM_NAMES debe tener un nombre por cada ParamType");

const char *domain_toString(DomainType domain)
{
    return domain < DOMAIN_COUNT ? DOMAIN_NAMES[domain] : "?";
}

const char *param_toString(ParamType param)
{
    return param < PARAM_COUNT ? PARAM_NAMES[param] : "?";
}

// Eventos que se escriben como comando; los demás son internos.
static const struct
{
    EventType type;
    const char *word;
} COMMAND_WORDS[] = {
    {EVT_SET, "SET"},     {EVT_GET, "GET"},     {EVT_START, "START"}, {EVT_STOP, "STOP"},
    {EVT_SAVE, "SAVE"},   {EVT_RESET, "RESET"}, {EVT_HELP, "HELP"},   {EVT_FACTORY, "FACTORY"},
};

const char *command_toString(EventType type)
{
    for (const auto &entry : COMMAND_WORDS)
        if (entry.type == type)
            return entry.word;
    return nullptr;
}

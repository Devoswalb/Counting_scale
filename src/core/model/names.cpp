#include "names.h"

static const char *const DOMAIN_NAMES[] = {
    "UNKNOWN", "MOTOR", "LED", "SENSOR", "CUSTOM", "MENU", "SYSTEM", "CLOCK", "OUT", "CONSOLE", "SPLASH"};

static const char *const PARAM_NAMES[] = {
    "UNKNOWN", "STATE", "SPEED", "DUTY", "TIME",
    "YEAR", "MONTH", "DAY", "HOUR", "MINUTE", "SECOND", "PULSE",
    "VALUE", "COUNT", "LOW", "HIGH",
    "ACCEL", "POS", "MOVE", "RUN", "HOME", "ORIGIN",
    "LEVEL", "LINE1", "LINE2"};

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

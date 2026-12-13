#include "domain_factory.h"

#include <Arduino.h>
#include <stddef.h>

#include "core/fsm/machine.h"
#include "core/model/names.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"
#include "modules/system/system.h"

// Sección de la configuración que corresponde a cada dominio.
static const struct
{
    DomainType domain;
    const char *key;
} SECTION_OF[] = {
    {DOMAIN_CUSTOM, "cust"},   {DOMAIN_OUTPUT, "out"},   {DOMAIN_SENSOR, "sens"},
    {DOMAIN_CONSOLE, "cons"},  {DOMAIN_SPLASH, "splash"},
    {DOMAIN_RECIPE, "rcp0"},   {DOMAIN_RECIPE, "rcp1"},  {DOMAIN_RECIPE, "rcp2"},
    {DOMAIN_RECIPE, "rcp3"},   {DOMAIN_WIFI, "wifi"},    {DOMAIN_COUNTER, "cnt"},
    {DOMAIN_SAMPLE, "smp"},    {DOMAIN_SCALE, "scl"},    {DOMAIN_PACK, "pkg"},
    {DOMAIN_BULK, "blk"},      {DOMAIN_POWER, "pwr"},
};

static bool pending = false;
static DomainType pending_domain = DOMAIN_UNKNOW;
static uint32_t pending_since = 0;

static bool has_sections(DomainType domain)
{
    for (const auto &entry : SECTION_OF)
        if (entry.domain == domain)
            return true;
    return false;
}

// Restablece todas las secciones del dominio (o todas, con DOMAIN_SYSTEM).
static bool reset_sections(DomainType domain)
{
    if (domain == DOMAIN_SYSTEM)
        return persistence_reset(nullptr);
    bool ok = true;
    for (const auto &entry : SECTION_OF)
        if (entry.domain == domain && !persistence_reset(entry.key))
            ok = false;
    return ok;
}

void domain_factory_request(DomainType domain)
{
    const bool all = domain == DOMAIN_SYSTEM;
    if (!all && !has_sections(domain))
    {
        pending = false;
        Console_Print(MSG_ERR, "FACTORY: %s has no stored config", domain_toString(domain));
        return;
    }

    const char *scope = all ? "ALL" : domain_toString(domain);
    const uint32_t now = millis();
    if (!pending || pending_domain != domain || now - pending_since > FACTORY_CONFIRM_MS)
    {
        pending = true;
        pending_domain = domain;
        pending_since = now;
        Console_Print(MSG_OUT, "FACTORY %s: restore defaults and restart? Repeat within %u s to confirm",
                      scope, static_cast<unsigned>(FACTORY_CONFIRM_MS / 1000));
        return;
    }

    pending = false;
    machine_safe_stop_all();
    if (!reset_sections(domain))
    {
        Console_Print(MSG_ERR, "FACTORY %s: write failed, not restarting", scope);
        return;
    }
    Console_Print(MSG_OUT, "FACTORY %s: defaults restored, restarting", scope);
    system_restart();
}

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
    {DOMAIN_CUSTOM, "cust"}, {DOMAIN_LED, "led"},       {DOMAIN_OUTPUT, "out"},
    {DOMAIN_SENSOR, "sens"}, {DOMAIN_MOTOR, "motor"},   {DOMAIN_CONSOLE, "cons"},
    {DOMAIN_SPLASH, "splash"},
};

static bool pending = false;
static DomainType pending_domain = DOMAIN_UNKNOW;
static uint32_t pending_since = 0;

static const char *section_key(DomainType domain)
{
    for (const auto &entry : SECTION_OF)
        if (entry.domain == domain)
            return entry.key;
    return nullptr;
}

void domain_factory_request(DomainType domain)
{
    const bool all = domain == DOMAIN_SYSTEM;
    const char *key = all ? nullptr : section_key(domain);
    if (!all && !key)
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
    if (!persistence_reset(key))
    {
        Console_Print(MSG_ERR, "FACTORY %s: write failed, not restarting", scope);
        return;
    }
    Console_Print(MSG_OUT, "FACTORY %s: defaults restored, restarting", scope);
    system_restart();
}

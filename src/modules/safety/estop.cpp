#include "estop.h"

#include <Arduino.h>
#include "config/pins.h"
#include "core/fsm/machine.h"

#define ESTOP_RELEASE_MS 50 // la liberación debe ser estable este tiempo

static bool active = false;
static uint32_t inactive_since = 0;

static bool read_active(void)
{
    return digitalRead(PIN_ESTOP) == ESTOP_ACTIVE_LEVEL;
}

void estop_init(void)
{
    pinMode(PIN_ESTOP, INPUT_PULLUP);
    active = false;
    inactive_since = millis();
    estop_update(); // si arranca pulsada, entrar en E-STOP desde el inicio
}

void estop_update(void)
{
    const uint32_t now = millis();

    if (read_active())
    {
        // Activación inmediata, sin antirrebote.
        inactive_since = now;
        if (!active)
        {
            active = true;
            machine_set_estop(true);
        }
        return;
    }

    if (active && now - inactive_since >= ESTOP_RELEASE_MS)
    {
        active = false;
        machine_set_estop(false);
    }
}

#include "app_init.h"

#include "config/pins.h"
#include "core/event/event_queue.h"
#include "core/fsm/machine.h"
#include "domains/domain_clock.h"
#include "domains/domain_custom.h"
#include "domains/domain_led.h"
#include "drivers/buzzer/buzzer.h"
#include "input/encoder/encoder.h"
#include "input/keypad/keypad.h"
#include "input/serial/serial_if.h"
#include "modules/clock/clock.h"
#include "modules/console/console.h"
#include "modules/led/led_module.h"
#include "modules/persistence/persistence.h"
#include "modules/safety/estop.h"
#include "modules/system/system.h"
#include "modules/ui/ui.h"
#include "platform/i2c/i2c_bus.h"

// LEDs de estado: reflejan el estado global de la máquina.
// Al cambiar de estado sustituyen lo que se haya configurado por comando.
static void status_leds(MachineState previous, MachineState current)
{
    (void)previous;
    const uint8_t err = static_cast<uint8_t>(led::LedId::ERROR);
    const uint8_t run = static_cast<uint8_t>(led::LedId::RUN);

    switch (current)
    {
    case MS_IDLE:
        led::stop(err);
        led::stop(run);
        break;
    case MS_RUNNING:
        led::stop(err);
        led::setDuty(run, 100);
        led::start(run);
        break;
    case MS_FAULT:
        led::setState(err, static_cast<int32_t>(led::StatusLedState::LED_ERROR));
        led::stop(run);
        break;
    case MS_ESTOP:
        led::setDuty(err, 100);
        led::start(err);
        led::stop(run);
        break;
    default:
        break;
    }
}

void app_init()
{
    // 1. Salida de diagnóstico lo antes posible.
    Console_SetMode(CONSOLE_ALL);
    serial_init();

    // 2. Núcleo.
    eventQueue_init();
    machine_init();

    // 3. Hardware básico y configuración persistente.
    buzzer_init(PIN_BUZZER);
    led::led_init();
    const bool storage_ok = persistence_init();
    domain_led_init();
    i2c_bus_init();
    clock_init();

    // 4. Dominios registrados en el núcleo.
    machine_register_domain(DOMAIN_LED, domain_led_ops());
    machine_register_domain(DOMAIN_CUSTOM, domain_custom_ops());
    machine_register_domain(DOMAIN_CLOCK, domain_clock_ops());
    machine_register_domain(DOMAIN_MENU, ui_ops());
    machine_add_state_listener(status_leds);

    // 5. Interfaz y entradas.
    ui_init();
    encoder_init();
    keypad_init();

    // 6. Diagnóstico y seguridad (pueden llevar a FAULT o E-STOP).
    system_init();
    if (!storage_ok)
        machine_raise_fault(FAULT_STORAGE);
    estop_init();
    system_enable_watchdog();
}

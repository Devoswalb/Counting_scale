#include "app_init.h"

#include "config/pins.h"
#include "core/event/event_queue.h"
#include "core/fsm/machine.h"
#include "domains/domain_clock.h"
#include "domains/domain_console.h"
#include "domains/domain_custom.h"
#include "domains/domain_factory.h"
#include "domains/domain_led.h"
#include "domains/domain_motor.h"
#include "domains/domain_output.h"
#include "domains/domain_sensor.h"
#include "domains/domain_splash.h"
#include "drivers/buzzer/buzzer.h"
#include "input/encoder/encoder.h"
#include "input/keypad/keypad.h"
#include "input/serial/serial_if.h"
#include "modules/clock/clock.h"
#include "modules/console/console.h"
#include "modules/led/led_module.h"
#include "modules/motor/motor.h"
#include "modules/output/output.h"
#include "modules/sensor/sensor.h"
#include "modules/persistence/persistence.h"
#include "modules/safety/estop.h"
#include "modules/system/system.h"
#include "modules/ui/ui.h"
#include "platform/i2c/i2c_bus.h"

// LEDs ERROR y RUN: su función final es indicar el estado de la máquina.
// Por ahora se controlan solo por comandos y menú (pruebas de menú y encoder),
// sin ningún cambio automático por estado. Para enlazarlos al estado:
// machine_add_state_listener() con una función que llame a led::start/stop.

void app_init()
{
    // 1. Salida de diagnóstico lo antes posible.
    Console_SetLevel(CONSOLE_DEFAULT_LEVEL); // hasta leer el nivel guardado
    serial_init();

    // 2. Núcleo.
    eventQueue_init();
    machine_init();

    // 3. Hardware básico y configuración persistente.
    buzzer_init(PIN_BUZZER);
    led::led_init();
    output_init(); // actuadores apagados lo antes posible
    const bool storage_ok = persistence_init();
    domain_console_init();
    domain_splash_init(); // antes de ui_init, que la muestra
    domain_led_init();
    domain_output_init();
    sensor_init();
    domain_sensor_init();
    motor_init(); // después de los sensores: usa los finales de carrera
    domain_motor_init();
    i2c_bus_init();
    clock_init();

    // 4. Dominios registrados en el núcleo.
    machine_register_domain(DOMAIN_LED, domain_led_ops());
    machine_register_domain(DOMAIN_CUSTOM, domain_custom_ops());
    machine_register_domain(DOMAIN_CLOCK, domain_clock_ops());
    machine_register_domain(DOMAIN_OUTPUT, domain_output_ops());
    machine_register_domain(DOMAIN_SENSOR, domain_sensor_ops());
    machine_register_domain(DOMAIN_MOTOR, domain_motor_ops());
    machine_register_domain(DOMAIN_CONSOLE, domain_console_ops());
    machine_register_domain(DOMAIN_SPLASH, domain_splash_ops());
    machine_set_factory_handler(domain_factory_request);
    machine_register_domain(DOMAIN_MENU, ui_ops());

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

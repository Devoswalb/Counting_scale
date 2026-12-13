#include "app_init.h"

#include "config/pins.h"
#include "core/event/event_queue.h"
#include "core/fsm/machine.h"
#include "domains/domain_clock.h"
#include "domains/domain_console.h"
#include "domains/domain_custom.h"
#include "domains/domain_factory.h"
#include "domains/domain_output.h"
#include "domains/domain_sensor.h"
#include "domains/domain_splash.h"
#include "domains/domain_recipe.h"
#include "domains/domain_wifi.h"
#include "domains/domain_counter.h"
#include "domains/domain_sample.h"
#include "domains/domain_scale.h"
#include "domains/domain_log.h"
#include "domains/domain_pack.h"
#include "domains/domain_bulk.h"
#include "domains/domain_power.h"
#include "drivers/buzzer/buzzer.h"
#include "input/encoder/encoder.h"
#include "input/keypad/keypad.h"
#include "input/serial/serial_if.h"
#include "modules/clock/clock.h"
#include "modules/console/console.h"
#include "modules/led/status_led.h"
#include "modules/output/output.h"
#include "modules/sensor/sensor.h"
#include "modules/persistence/persistence.h"
#include "modules/scale/scale.h"
#include "modules/bulk/bulk_mode.h"
#include "modules/field_log/field_log.h"
#include "modules/packing/packing.h"
#include "modules/power/power.h"
#include "modules/safety/estop.h"
#include "modules/system/system.h"
#include "modules/ui/ui.h"
#include "platform/i2c/i2c_bus.h"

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
    status_led_init(); // refleja el estado de la máquina desde el arranque
    output_init(); // actuadores apagados lo antes posible
    power_init();  // 3,3 V de los periféricos (HX711, pantalla, RTC)
    const bool storage_ok = persistence_init();
    domain_console_init();
    domain_splash_init(); // antes de ui_init, que la muestra
    domain_recipe_init();
    domain_wifi_init(); // conecta si estaba guardado así (no bloquea)
    domain_output_init();
    sensor_init();
    domain_sensor_init();
    domain_counter_init(); // tras los sensores: asigna las entradas guardadas
    scale_init();
    field_log_init(); // LittleFS: registro de campo (sin él, el equipo funciona igual)
    domain_sample_init(); // tras la balanza: objetivo y riesgos guardados
    packing_init();       // tras el muestreo: verificación guardada
    bulk_init();          // conteo a granel: muestra, CV y ruido guardados
    i2c_bus_init();
    clock_init();

    // 4. Dominios registrados en el núcleo.
    machine_register_domain(DOMAIN_CUSTOM, domain_custom_ops());
    machine_register_domain(DOMAIN_CLOCK, domain_clock_ops());
    machine_register_domain(DOMAIN_OUTPUT, domain_output_ops());
    machine_register_domain(DOMAIN_SENSOR, domain_sensor_ops());
    machine_register_domain(DOMAIN_CONSOLE, domain_console_ops());
    machine_register_domain(DOMAIN_SPLASH, domain_splash_ops());
    machine_register_domain(DOMAIN_RECIPE, domain_recipe_ops());
    machine_register_domain(DOMAIN_WIFI, domain_wifi_ops());
    machine_register_domain(DOMAIN_COUNTER, domain_counter_ops());
    machine_register_domain(DOMAIN_SCALE, domain_scale_ops());
    machine_register_domain(DOMAIN_SAMPLE, domain_sample_ops());
    machine_register_domain(DOMAIN_LOG, domain_log_ops());
    machine_register_domain(DOMAIN_PACK, domain_pack_ops());
    machine_register_domain(DOMAIN_BULK, domain_bulk_ops());
    machine_register_domain(DOMAIN_POWER, domain_power_ops());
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

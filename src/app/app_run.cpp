#include "app_run.h"

#include "core/fsm/machine.h"
#include "drivers/buzzer/buzzer.h"
#include "input/encoder/encoder.h"
#include "input/keypad/keypad.h"
#include "input/serial/serial_if.h"
#include "modules/clock/clock.h"
#include "modules/console/console.h"
#include "modules/counter/counter.h"
#include "modules/led/status_led.h"
#include "input/recipe/recipe_runner.h"
#include "modules/net/net.h"
#include "modules/output/output.h"
#include "modules/power/power.h"
#include "modules/safety/estop.h"
#include "modules/scale/scale.h"
#include "modules/sensor/sensor.h"
#include "modules/ui/ui.h"

// Ninguna de estas funciones debe bloquear: el watchdog reinicia la placa
// si una vuelta de loop() tarda más de ~5 s.
void app_run()
{
    // Seguridad primero.
    estop_update();

    // Entradas.
    sensor_update();
    counter_update(); // suma las activaciones recién leídas
    scale_update();   // muestras de la balanza; avisa al muestreo en cada meseta
    serial_update();
    encoder_update();
    keypad_tick();
    recipe_runner_update(); // lanza el paso siguiente de la receta en marcha

    // Núcleo: procesa eventos y los reparte a los dominios.
    machine_update();

    // Servicios.
    net_update(); // WiFi y dashboard web
    clock_update();
    power_update(); // apagado automático

    // Salidas.
    ui_update();
    buzzer_tick();
    status_led_update();
    output_update();
    Console_Update();
}

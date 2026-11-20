#include "status_led.h"

#include "config/pins.h"
#include "drivers/led_pwm/led_pwm.h"

static LedPWM led(PIN_LED_STATUS);

static const StatusLedPattern PATTERNS[MS_COUNT] = {
    {1000, 10},  // IDLE: latido
    {1000, 100}, // RUNNING: fijo
    {400, 50},   // FAULT
    {150, 50},   // E-STOP
};

StatusLedPattern status_led_pattern(MachineState state)
{
    return state < MS_COUNT ? PATTERNS[state] : PATTERNS[MS_FAULT];
}

static void show(MachineState state)
{
    const StatusLedPattern p = status_led_pattern(state);
    led.run_led(p.period_ms, p.duty);
}

static void on_state_change(MachineState previous, MachineState current)
{
    (void)previous;
    show(current);
}

void status_led_init(void)
{
    led.init();
    machine_add_state_listener(on_state_change);
    show(machine_get_state());
}

void status_led_update(void)
{
    led.update();
}

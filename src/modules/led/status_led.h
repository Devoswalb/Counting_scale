#pragma once

#include <stdint.h>
#include "core/fsm/machine.h"

// LED de estado (PIN_LED_STATUS): refleja el estado de la máquina con el driver
// led_pwm. No tiene comandos ni menú: nada más lo controla.
//
//   IDLE     destello corto cada segundo (1000 ms, 10 %)
//   RUNNING  encendido fijo
//   FAULT    parpadeo rápido (400 ms, 50 %)
//   E-STOP   parpadeo muy rápido (150 ms, 50 %)

typedef struct
{
    uint16_t period_ms;
    uint8_t duty; // % encendido; 100 = fijo
} StatusLedPattern;

// Inicializa el LED, se suscribe a los cambios de estado y muestra el actual.
// Llamar después de machine_init().
void status_led_init(void);
void status_led_update(void);

// Patrón de cada estado (para pruebas y diagnóstico).
StatusLedPattern status_led_pattern(MachineState state);

#pragma once

#include <stdint.h>
#include "config/pins.h"

// Tabla de actuadores de la máquina. Cada fila es un actuador direccionable
// como OUT <id>, en el orden de la tabla. Para añadir uno: una fila nueva,
// un pin libre en pins.h y, si se quiere conservar su configuración,
// subir CONFIG_VERSION (machine_config.h).

enum class ActuatorKind : uint8_t
{
    DIGITAL, // ON/OFF, pulso y parpadeo: relés, válvulas, señalizadores
    PWM      // nivel 0..100 %: ventiladores, LEDs de potencia
};

struct ActuatorDef
{
    const char *name;   // nombre para mostrar (máx. 8 caracteres en el LCD)
    uint8_t pin;
    ActuatorKind kind;
    bool active_low;    // true: activo con el pin en LOW (módulos de relé típicos)
    uint32_t pwm_freq;  // Hz, solo PWM
};

// GPIO 5 y 15 tienen pull-up durante el arranque: un relé activo en bajo
// queda apagado hasta que el firmware toma el control.
static const ActuatorDef ACTUATOR_TABLE[] = {
    {"RELAY1", PIN_OUT_RELAY1, ActuatorKind::DIGITAL, true, 0},
    {"PWM1", PIN_OUT_PWM1, ActuatorKind::PWM, false, 1000},
};

constexpr uint8_t ACTUATOR_COUNT = sizeof(ACTUATOR_TABLE) / sizeof(ACTUATOR_TABLE[0]);

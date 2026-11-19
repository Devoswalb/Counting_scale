#pragma once

#include <stdint.h>
#include "config/pins.h"

// Motores paso a paso con driver A4988: máximo 2 (MOTOR 0 y MOTOR 1).
// El ENABLE es compartido (activo en bajo): habilita o deshabilita ambos drivers.

struct MotorDef
{
    const char *name; // nombre para mostrar (máx. 8 caracteres en el LCD)
    uint8_t step_pin;
    uint8_t dir_pin;
};

static const MotorDef MOTOR_TABLE[] = {
    {"MOTOR1", PIN_MOTOR1_STEP, PIN_MOTOR1_DIR},
    {"MOTOR2", PIN_MOTOR2_STEP, PIN_MOTOR2_DIR},
};

constexpr uint8_t MOTOR_COUNT = sizeof(MOTOR_TABLE) / sizeof(MOTOR_TABLE[0]);
constexpr uint8_t MOTOR_MAX_COUNT = 2;

static_assert(MOTOR_COUNT >= 1 && MOTOR_COUNT <= MOTOR_MAX_COUNT,
              "La máquina admite 1 o 2 motores paso a paso");

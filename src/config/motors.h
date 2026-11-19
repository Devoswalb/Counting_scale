#pragma once

#include <stdint.h>
#include "config/pins.h"
#include "config/sensors.h"

// Motores paso a paso con driver A4988: máximo 2 (MOTOR 0 y MOTOR 1).
// El ENABLE es compartido (activo en bajo): se activa mientras algún motor se
// mueve y se desactiva MOTOR_DISABLE_DELAY_MS después (el motor queda sin par
// de retención en reposo: el A4988 no se calienta, pero un eje cargado puede
// desplazarse).

constexpr int8_t MOTOR_NO_LIMIT = -1;

constexpr uint16_t MOTOR_DISABLE_DELAY_MS = 1000;
constexpr int32_t MOTOR_MAX_SPEED = 50000;      // pasos/s
constexpr int32_t MOTOR_MAX_ACCEL = 1000000;    // pasos/s²
constexpr int32_t MOTOR_POS_LIMIT = 10000000;   // ±pasos
constexpr int32_t MOTOR_HOME_MAX_SPEED = 1000;  // pasos/s: el homing nunca va más rápido
constexpr int32_t MOTOR_HOME_MAX_STEPS = 200000; // recorrido máximo buscando el final de carrera

struct MotorDef
{
    const char *name; // nombre para mostrar (máx. 8 caracteres en el LCD)
    uint8_t step_pin;
    uint8_t dir_pin;
    int8_t limit_sensor; // id en SENSOR_TABLE del final de carrera, o MOTOR_NO_LIMIT
};

static const MotorDef MOTOR_TABLE[] = {
    {"MOTOR1", PIN_MOTOR1_STEP, PIN_MOTOR1_DIR, SENSOR_ID_HOME1},
    {"MOTOR2", PIN_MOTOR2_STEP, PIN_MOTOR2_DIR, SENSOR_ID_HOME2},
};

constexpr uint8_t MOTOR_COUNT = sizeof(MOTOR_TABLE) / sizeof(MOTOR_TABLE[0]);
constexpr uint8_t MOTOR_MAX_COUNT = 2;

static_assert(MOTOR_COUNT >= 1 && MOTOR_COUNT <= MOTOR_MAX_COUNT,
              "La máquina admite 1 o 2 motores paso a paso");

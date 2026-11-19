#pragma once

#include <stdint.h>
#include "config/actuators.h"
#include "config/sensors.h"
#include "config/motors.h"

#define CONFIG_MAGIC 0x43464731 // "CFG1"

// Incrementar al cambiar MachineConfig: las copias guardadas con otra
// versión se descartan y se cargan los valores por defecto.
#define CONFIG_VERSION 5

#define CONFIG_CUSTOM_SLOTS 10
#define CONFIG_CUSTOM_LEN 17 // 16 caracteres + terminador
#define CONFIG_LED_COUNT 2
#define CONFIG_OUTPUT_COUNT ACTUATOR_COUNT
#define CONFIG_SENSOR_COUNT SENSOR_COUNT
#define CONFIG_MOTOR_COUNT MOTOR_COUNT

typedef char custom_type[CONFIG_CUSTOM_LEN];

// Parámetros de arranque de una salida (LED o actuador).
typedef struct
{
    uint16_t time_ms; // periodo de parpadeo (0..60000)
    uint8_t duty;     // porcentaje encendido o nivel PWM (0..100)
} OutputConfig;

// Umbrales de un sensor analógico (sin uso en los digitales).
typedef struct
{
    int32_t low;
    int32_t high;
} SensorConfig;

// Parámetros de arranque de un motor paso a paso.
typedef struct
{
    uint32_t speed;   // pasos/s
    uint32_t accel;   // pasos/s²
    int8_t home_dir;  // dirección del final de carrera (+1 / -1)
} MotorConfig;

typedef struct
{
    custom_type customer[CONFIG_CUSTOM_SLOTS]; // textos libres (SAVE CUSTOM <id> "texto")
    OutputConfig led[CONFIG_LED_COUNT];        // valores con los que arranca cada LED
    OutputConfig out[CONFIG_OUTPUT_COUNT];     // valores con los que arranca cada actuador
    SensorConfig sensor[CONFIG_SENSOR_COUNT];  // umbrales de cada sensor analógico
    MotorConfig motor[CONFIG_MOTOR_COUNT];     // velocidad, aceleración y homing de cada motor
} MachineConfig;

void machine_config_set_defaults(MachineConfig *cfg);

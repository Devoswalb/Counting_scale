#pragma once

#include <stdint.h>
#include "config/actuators.h"

#define CONFIG_MAGIC 0x43464731 // "CFG1"

// Incrementar al cambiar MachineConfig: las copias guardadas con otra
// versión se descartan y se cargan los valores por defecto.
#define CONFIG_VERSION 3

#define CONFIG_CUSTOM_SLOTS 10
#define CONFIG_CUSTOM_LEN 17 // 16 caracteres + terminador
#define CONFIG_LED_COUNT 2
#define CONFIG_OUTPUT_COUNT ACTUATOR_COUNT

typedef char custom_type[CONFIG_CUSTOM_LEN];

// Parámetros de arranque de una salida (LED o actuador).
typedef struct
{
    uint16_t time_ms; // periodo de parpadeo (0..60000)
    uint8_t duty;     // porcentaje encendido o nivel PWM (0..100)
} OutputConfig;

typedef struct
{
    custom_type customer[CONFIG_CUSTOM_SLOTS]; // textos libres (SAVE CUSTOM <id> "texto")
    OutputConfig led[CONFIG_LED_COUNT];        // valores con los que arranca cada LED
    OutputConfig out[CONFIG_OUTPUT_COUNT];     // valores con los que arranca cada actuador
} MachineConfig;

void machine_config_set_defaults(MachineConfig *cfg);

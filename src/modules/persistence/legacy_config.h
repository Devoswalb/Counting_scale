#pragma once

#include <stdint.h>
#include "config/machine_config.h"

// Formato anterior (hasta CONFIG_VERSION 5): toda la configuración en un único
// bloque, con dos copias (claves "cfgA" y "cfgB") y un contador para elegir la
// más reciente. Solo se usa para importarla una vez al formato por secciones.

#define LEGACY_CONFIG_MAGIC 0x43464731 // "CFG1"
#define LEGACY_CONFIG_VERSION 5
#define LEGACY_SLOT_A_KEY "cfgA"
#define LEGACY_SLOT_B_KEY "cfgB"

typedef struct
{
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    uint32_t counter;
} LegacyConfigHeader;

// Contenido de la v5: los bloques que existían entonces. Está congelado: no
// cambiarlo aunque MachineConfig crezca; las secciones añadidas después
// (consola, pantalla inicial...) toman sus valores por defecto al importar.
// Si cambia el número de filas de una tabla, el tamaño no coincide y se usan
// valores por defecto, sin riesgo de interpretar mal los datos.
typedef struct
{
    custom_type customer[CONFIG_CUSTOM_SLOTS];
    OutputConfig led[2]; // LEDs: eliminados, se ignoran al importar
    OutputConfig out[CONFIG_OUTPUT_COUNT];
    SensorConfig sensor[CONFIG_SENSOR_COUNT];
    struct
    {
        uint32_t speed;
        uint32_t accel;
        int8_t home_dir;
    } motor[2]; // motores: eliminados, se ignoran al importar
} LegacyMachineConfigV5;

typedef struct
{
    LegacyConfigHeader header;
    LegacyMachineConfigV5 config;
    uint32_t crc;
} LegacyConfigSlot;

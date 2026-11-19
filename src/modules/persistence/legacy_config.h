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

// La v5 tenía exactamente el MachineConfig actual. Si MachineConfig cambia,
// la importación deja de aplicar (el tamaño no coincide) y se usan valores
// por defecto, sin riesgo de interpretar mal los datos.
typedef struct
{
    LegacyConfigHeader header;
    MachineConfig config;
    uint32_t crc;
} LegacyConfigSlot;

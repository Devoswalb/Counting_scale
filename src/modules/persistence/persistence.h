#pragma once

#include "config_slot.h"

#define SLOT_A_KEY "cfgA"
#define SLOT_B_KEY "cfgB"

// Carga la configuración (o los valores por defecto). Devuelve false si el
// almacenamiento no está disponible: la configuración queda solo en RAM.
bool persistence_init(void);
bool persistence_load(MachineConfig *out);
void persistence_save(const MachineConfig *config);

// Desde los modulos:

const MachineConfig* machine_config_get(void);

MachineConfig* machine_config_edit(void);

void machine_config_mark_dirty(void);

bool machine_config_save(void);

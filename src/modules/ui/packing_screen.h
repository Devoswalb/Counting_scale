#pragma once

#include <stdint.h>

#include "lib/weigh_core/packer.h"
#include "sampling_screen.h"

// Pantalla del modo conteo de paquetes: 4 líneas de 20 caracteres, en ASCII.
// Solo da formato (se prueba en el PC). `k_entry`: el número que el operario
// está marcando con el encoder al verificar.

void packing_screen_format(const weigh::PackCounter &counter, uint16_t k_entry,
                           char lines[SAMPLING_SCREEN_LINES][SAMPLING_SCREEN_WIDTH + 1]);

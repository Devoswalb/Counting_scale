#pragma once

#include <stdint.h>

#include "lib/weigh_core/bulk.h"
#include "sampling_screen.h"

// Pantalla del conteo a granel: 4 líneas de 20 caracteres, en ASCII. Solo da
// formato (se prueba en el PC). `n_entry`: las piezas de la muestra que el
// operario está marcando con el encoder.

void bulk_screen_format(const weigh::BulkCounter &counter, uint16_t n_entry,
                        char lines[SAMPLING_SCREEN_LINES][SAMPLING_SCREEN_WIDTH + 1]);

#pragma once

#include "lib/weigh_core/session.h"

// Pantalla del modo muestreo: 4 líneas de 20 caracteres (LCD 20x4 u OLED).
// Solo da formato: no lee hardware ni el reloj, para poder probarla en el PC.
// Texto en ASCII: ni la LCD ni la fuente de la OLED tienen tildes.

#define SAMPLING_SCREEN_LINES 4
#define SAMPLING_SCREEN_WIDTH 20

void sampling_screen_format(const weigh::SamplingSession &session,
                            char lines[SAMPLING_SCREEN_LINES][SAMPLING_SCREEN_WIDTH + 1]);

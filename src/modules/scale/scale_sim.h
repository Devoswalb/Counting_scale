#pragma once

#include <stdint.h>

// Simulador del HX711 con una célula de carga: 80 muestras por segundo, ruido
// de ~0,03 g y una oscilación amortiguada cada vez que cambia el peso (como al
// dejar una pieza en la bandeja). Entrega gramos directamente.

void scale_sim_reset(void);
void scale_sim_set_load_mg(int32_t mg);
int32_t scale_sim_get_load_mg(void);

// Devuelve true si toca una muestra nueva en `now_ms` (cada 12 ms).
bool scale_sim_poll(uint32_t now_ms, float *grams);

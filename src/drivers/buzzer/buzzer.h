#pragma once

#include <stdint.h>

void buzzer_init(uint8_t pin);

// freq: Hz
// duration: ms (tiempo encendido)
// repeat: veces que se repite
void buzzer_play(uint16_t freq, uint16_t duration, uint8_t repeat);

// Dos notas seguidas: `low` y luego `high`, cada una `duration` ms (la
// segunda dura el doble, para que la subida se oiga como cierre).
void buzzer_chime(uint16_t low, uint16_t high, uint16_t duration);

// Aviso de "correcto": una nota y su quinta justa (3:2), de grave a agudo.
void buzzer_ok(void);

void buzzer_tick(void);

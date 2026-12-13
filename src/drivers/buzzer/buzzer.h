#pragma once

#include <stdint.h>

void buzzer_init(uint8_t pin);

// freq: Hz
// duration: ms (tiempo encendido)
// repeat: veces que se repite
void buzzer_play(uint16_t freq, uint16_t duration, uint8_t repeat);

// Dos notas seguidas: `first` y luego `second`, la primera `duration` ms y
// la segunda el doble (se oye como cierre).
void buzzer_chime(uint16_t first, uint16_t second, uint16_t duration);

// Aviso de "correcto": una nota y su quinta justa (3:2), de grave a agudo.
void buzzer_ok(void);

// Aviso de apagado: la misma quinta que buzzer_ok, de agudo a grave.
void buzzer_off(void);

// true mientras suena una secuencia.
bool buzzer_busy(void);

void buzzer_tick(void);

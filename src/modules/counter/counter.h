#pragma once

#include <stdint.h>

// Contadores de activaciones asignables a cualquier entrada (sensor).
//
// Cada contador suma las activaciones de su entrada (flancos 0 -> 1 de STATE,
// tras el antirrebote; en las analógicas, cada vez que se alcanza HIGH) desde
// que se asigna o se borra. Se apoya en el recuento del propio sensor, así que
// no pierde flancos aunque el loop vaya lento.
//
// La cuenta NO se guarda: vuelve a 0 al reiniciar. La asignación de entrada sí
// puede guardarse (dominio COUNTER, SAVE).

#define COUNTER_COUNT 4
#define COUNTER_NO_INPUT (-1)

void counter_init(void);
void counter_update(void); // después de sensor_update()

bool counter_valid(uint8_t id);
bool counter_assign(uint8_t id, int8_t input); // sensor 0..n-1 o COUNTER_NO_INPUT; pone la cuenta a 0
int8_t counter_input(uint8_t id);              // COUNTER_NO_INPUT si no tiene
int32_t counter_value(uint8_t id);
bool counter_set_value(uint8_t id, int32_t value); // 0 = borrar
void counter_set_running(uint8_t id, bool running); // pausa: las activaciones no cuentan
bool counter_running(uint8_t id);

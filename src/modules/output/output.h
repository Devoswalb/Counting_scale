#pragma once

#include <stdint.h>
#include <stdbool.h>

// Actuadores definidos en config/actuators.h, direccionados por índice.
//
// DIGITAL: estado ON/OFF, pulso de N ms y parpadeo (TIME = periodo, DUTY = %).
// PWM:     nivel DUTY (0..100 %); STATE 1 lo aplica, STATE 0 lo pone a 0.
//
// Todas las funciones validan id y valores y devuelven false sin tocar la
// salida si algo no es válido. Las lecturas devuelven -1 con un id inválido.

constexpr int32_t OUTPUT_MAX_TIME_MS = 60000;
constexpr int32_t OUTPUT_MAX_DUTY = 100;

void output_init(void);
void output_update(void);

uint8_t output_count(void);
bool output_valid(uint8_t id);
bool output_is_pwm(uint8_t id);
const char *output_name(uint8_t id);

bool output_set_state(uint8_t id, int32_t state); // 0 apagado, 1 encendido
bool output_pulse(uint8_t id, int32_t ms);        // solo DIGITAL, 1..60000 ms
bool output_set_time(uint8_t id, int32_t ms);     // solo DIGITAL: periodo de parpadeo
bool output_set_duty(uint8_t id, int32_t percent); // DIGITAL: duty de parpadeo; PWM: nivel
bool output_start(uint8_t id);                    // DIGITAL: parpadeo; PWM: aplica el nivel
bool output_stop(uint8_t id);

int32_t output_get_state(uint8_t id); // 1 activo, 0 inactivo
int32_t output_get_time(uint8_t id);  // periodo configurado
int32_t output_get_duty(uint8_t id);  // duty / nivel configurado

// Estado seguro: todos los actuadores apagados.
void output_all_off(void);

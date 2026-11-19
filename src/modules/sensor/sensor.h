#pragma once

#include <stdint.h>
#include <stdbool.h>

// Sensores definidos en config/sensors.h, direccionados por índice.
//
// DIGITAL: STATE = nivel lógico con antirrebote (1 = activo, según polaridad).
//          VALUE = STATE.
// ANALOG:  VALUE = lectura en mV, filtrada y escalada a unidades.
//          STATE = umbral con histéresis: 1 al llegar a HIGH, 0 al bajar a LOW.
// COUNT:   número de activaciones (flancos 0 -> 1 de STATE) desde el arranque
//          o desde el último SET COUNT.
//
// Con el monitor activo, cada cambio de STATE se imprime por consola.
// Las lecturas devuelven -1 con un id inválido (salvo VALUE/LOW/HIGH, que
// pueden ser negativos: comprobar sensor_valid antes).

constexpr int32_t SENSOR_LIMIT = 1000000; // rango admitido para umbrales y valores

void sensor_init(void);
void sensor_update(void);

uint8_t sensor_count(void);
bool sensor_valid(uint8_t id);
bool sensor_is_analog(uint8_t id);
const char *sensor_name(uint8_t id);
const char *sensor_unit(uint8_t id);

int32_t sensor_get_state(uint8_t id);
int32_t sensor_get_value(uint8_t id);
int32_t sensor_get_mv(uint8_t id); // ANALOG: mV filtrados; DIGITAL: 0
int32_t sensor_get_count(uint8_t id);
bool sensor_set_count(uint8_t id, int32_t value); // 0..SENSOR_LIMIT

// Solo ANALOG. Deben cumplir LOW <= HIGH.
int32_t sensor_get_low(uint8_t id);
int32_t sensor_get_high(uint8_t id);
bool sensor_set_low(uint8_t id, int32_t value);
bool sensor_set_high(uint8_t id, int32_t value);

bool sensor_set_monitor(uint8_t id, bool enabled);
bool sensor_get_monitor(uint8_t id);

#pragma once

#include <stdint.h>
#include "config/pins.h"

// Tabla de sensores de la máquina. Cada fila es un sensor direccionable como
// SENSOR <id>, en el orden de la tabla. Para añadir uno: una fila nueva y un
// pin libre en pins.h. Añadir o quitar filas cambia la configuración guardada
// (se cargan valores por defecto una vez).
//
// GPIO 34, 35, 36 y 39 son solo de entrada y NO tienen pull-up interno:
// los contactos secos necesitan una resistencia externa (10 kΩ a 3,3 V).
// GPIO 13 y 14 sí lo tienen (pull_up = true).
// Ninguna entrada admite más de 3,3 V: los sensores industriales de 24 V
// necesitan optoacoplador o divisor.

enum class SensorKind : uint8_t
{
    DIGITAL_IN, // final de carrera, inductivo, barrera: estado 0/1 y contador
    ANALOG_IN   // potenciómetro, NTC, 0-10 V, 4-20 mA: valor escalado + umbral
};

struct SensorDef
{
    const char *name;     // nombre para mostrar (máx. 8 caracteres en el LCD)
    uint8_t pin;
    SensorKind kind;

    // DIGITAL
    bool active_low;      // true: activo con el pin en LOW (contacto a GND, NPN)
    bool pull_up;         // true: activar el pull-up interno (no existe en 34-39)
    uint16_t debounce_ms; // tiempo que la lectura debe ser estable

    // ANALOG: recta (in_min_mv, out_min) - (in_max_mv, out_max), con recorte.
    int32_t in_min_mv;
    int32_t in_max_mv;
    int32_t out_min;
    int32_t out_max;
    const char *unit;     // unidad del valor escalado

    // ANALOG: umbrales por defecto (STATE = 1 al llegar a HIGH, 0 al bajar a LOW).
    int32_t default_low;
    int32_t default_high;
};

static const SensorDef SENSOR_TABLE[] = {
    // name      pin            kind                 a.low  p.up  deb  in_min in_max out_min out_max unit  low   high
    {"LIMIT1", PIN_SENSOR1, SensorKind::DIGITAL_IN, true, false, 10, 0, 0, 0, 0, "", 0, 0},
    {"SENS2", PIN_SENSOR2, SensorKind::DIGITAL_IN, true, false, 10, 0, 0, 0, 0, "", 0, 0},
    {"POT1", PIN_SENSOR3, SensorKind::ANALOG_IN, false, false, 0, 0, 3300, 0, 100, "%", 40, 60},
    {"AN2", PIN_SENSOR4, SensorKind::ANALOG_IN, false, false, 0, 0, 3300, 0, 3300, "mV", 1300, 2000},
    // Finales de carrera de los motores (contacto a GND). Antirrebote corto:
    // a 1000 pasos/s, 3 ms son 3 pasos de recorrido extra.
    {"HOME1", PIN_HOME1, SensorKind::DIGITAL_IN, true, true, 3, 0, 0, 0, 0, "", 0, 0},
    {"HOME2", PIN_HOME2, SensorKind::DIGITAL_IN, true, true, 3, 0, 0, 0, 0, "", 0, 0},
};

// Índices de los finales de carrera en SENSOR_TABLE (ver config/motors.h).
constexpr uint8_t SENSOR_ID_HOME1 = 4;
constexpr uint8_t SENSOR_ID_HOME2 = 5;

constexpr uint8_t SENSOR_COUNT = sizeof(SENSOR_TABLE) / sizeof(SENSOR_TABLE[0]);

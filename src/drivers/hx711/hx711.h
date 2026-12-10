#pragma once

#include <stdint.h>

#include "hx711_protocol.h"

// Driver del HX711 (amplificador y ADC de 24 bits de la célula de carga).
//
// No bloquea: hx711_read() devuelve false si no hay conversión lista. La
// lectura dura unos 55 µs con las interrupciones desactivadas (si SCK quedara
// en alto más de 60 µs, el HX711 se apagaría).
//
// Ritmo: 10 conversiones por segundo con el pin RATE del módulo a GND (lo
// habitual) o 80 con RATE a VCC. La balanza mide el ritmo y ajusta la detección
// de lecturas estables; con 80/s cada pieza se registra antes.
//
// Pines en config/pins.h (PIN_HX711_DOUT, PIN_HX711_SCK).

enum class Hx711Read : uint8_t
{
    NONE,      // no hay conversión lista
    OK,        // conversión leída en *value
    BAD_WIRING // DOUT no subió tras la lectura: no responde un HX711 (valor no válido)
};

void hx711_begin(uint8_t pin_dout, uint8_t pin_sck, Hx711Gain gain = Hx711Gain::A128);
bool hx711_ready(void);                // hay una conversión esperando
Hx711Read hx711_read(int32_t *value);  // la lee si está lista
void hx711_power_down(void);
void hx711_power_up(void);        // la primera conversión tarda ~400 ms

#pragma once

#include <stdint.h>

// Protocolo serie del HX711, sin hardware (se prueba con un HX711 simulado).
//
// El HX711 baja DOUT cuando tiene una conversión lista. Se leen 24 bits, el más
// significativo primero, con un pulso de SCK por bit; los pulsos extra (1 a 3)
// eligen canal y ganancia de la conversión siguiente. Si SCK se queda en alto
// más de 60 µs, el HX711 se apaga: la lectura debe hacerse sin interrupciones.
//
// El valor es complemento a dos de 24 bits: 0x800000 .. 0x7FFFFF. Los extremos
// indican entrada saturada (célula sobrecargada, mal conectada o dañada).

enum class Hx711Gain : uint8_t
{
    A128 = 25, // canal A, ganancia 128 (la de la célula de carga)
    B32 = 26,  // canal B, ganancia 32
    A64 = 27   // canal A, ganancia 64
};

struct Hx711Io
{
    void (*set_sck)(bool high);
    bool (*read_dout)(void);
    void (*wait_us)(uint32_t us); // puede ser nullptr
};

constexpr int32_t HX711_MIN = -8388608; // 0x800000
constexpr int32_t HX711_MAX = 8388607;  // 0x7FFFFF

// 24 bits en complemento a dos → entero con signo.
int32_t hx711_sign_extend(uint32_t raw24);

// Lee una conversión (DOUT ya en bajo) y deja programada la ganancia.
int32_t hx711_shift_in(const Hx711Io &io, Hx711Gain gain);

// Lee una conversión y comprueba que el HX711 respondió: tras los pulsos,
// un HX711 sube DOUT y lo deja en alto hasta la conversión siguiente (al
// menos 12 ms). Si DOUT sigue en bajo, lo que se leyó no viene de un HX711
// (DOUT unido a SCK o a GND, mal contacto): devuelve false y el valor no vale.
bool hx711_read_checked(const Hx711Io &io, Hx711Gain gain, int32_t *value);

inline bool hx711_saturated(int32_t value)
{
    return value <= HX711_MIN || value >= HX711_MAX;
}

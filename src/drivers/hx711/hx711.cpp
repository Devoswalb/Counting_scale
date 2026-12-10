#include "hx711.h"

#include <Arduino.h>

namespace
{
uint8_t dout_pin = 0xFF;
uint8_t sck_pin = 0xFF;
Hx711Gain gain_sel = Hx711Gain::A128;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

void set_sck(bool high)
{
    digitalWrite(sck_pin, high ? HIGH : LOW);
}

bool read_dout(void)
{
    return digitalRead(dout_pin) == HIGH;
}

void wait_us(uint32_t us)
{
    delayMicroseconds(us);
}

const Hx711Io IO = {set_sck, read_dout, wait_us};
} // namespace

void hx711_begin(uint8_t pin_dout, uint8_t pin_sck, Hx711Gain gain)
{
    dout_pin = pin_dout;
    sck_pin = pin_sck;
    gain_sel = gain;
    // Con pull-up, un HX711 desconectado nunca parece listo (DOUT en alto).
    pinMode(dout_pin, INPUT_PULLUP);
    pinMode(sck_pin, OUTPUT);
    digitalWrite(sck_pin, LOW); // SCK en bajo: encendido
}

bool hx711_ready(void)
{
    return dout_pin != 0xFF && digitalRead(dout_pin) == LOW;
}

Hx711Read hx711_read(int32_t *value)
{
    if (!hx711_ready())
        return Hx711Read::NONE;
    int32_t v = 0;
    portENTER_CRITICAL(&mux);
    const bool released = hx711_read_checked(IO, gain_sel, &v);
    portEXIT_CRITICAL(&mux);
    *value = v;
    return released ? Hx711Read::OK : Hx711Read::BAD_WIRING;
}

void hx711_power_down(void)
{
    digitalWrite(sck_pin, LOW);
    digitalWrite(sck_pin, HIGH);
    delayMicroseconds(70); // > 60 µs en alto: se apaga
}

void hx711_power_up(void)
{
    digitalWrite(sck_pin, LOW);
}

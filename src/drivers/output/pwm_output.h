#pragma once
#include <Arduino.h>

// Salida PWM por hardware (periférico LEDC del ESP32): ventiladores,
// regulación de LEDs de potencia, válvulas proporcionales...
// El nivel se expresa en porcentaje (0..100).
class PwmOutput
{
public:
  PwmOutput(uint8_t pin, uint32_t freqHz, bool active_low = false);

  bool init(); // asocia el pin al LEDC y deja el nivel en 0

  void set_level(uint8_t percent); // 0..100, se aplica al momento
  uint8_t level() const { return _level; }

private:
  uint8_t _pin;
  uint32_t _freqHz;
  bool _activeLow;
  uint8_t _level = 0;
};

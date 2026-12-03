#pragma once
#include <Arduino.h>

// Salida digital temporizada sin bloqueo para actuadores: relés, válvulas, señalizadores.
// (Los LEDs de estado usan su propio driver, drivers/led_pwm.)
//
// Modos: apagada, encendida fija, pulso único de N ms y parpadeo (periodo + duty).
// `active_low` invierte el nivel eléctrico (p. ej. módulos de relé que se
// activan con el pin en LOW). "Encendida" siempre significa "activa".
class TimedOutput
{
public:
  enum class Mode : uint8_t
  {
    OFF,
    ON,
    PULSE,
    BLINK
  };

  explicit TimedOutput(uint8_t pin, bool active_low = false);

  void init(); // configura el pin y deja la salida apagada

  void off();
  void on();
  void pulse(uint32_t ms); // activa y se apaga sola tras `ms`

  // Parpadeo: duty 0 o periodo 0 -> apagada; duty >= 100 -> encendida fija.
  void blink(uint32_t periodMs, uint8_t dutyPercent);

  // Parámetros de parpadeo que usará start(). Si ya parpadea, se aplican al momento.
  void set_time(uint32_t value);
  void set_duty(uint8_t value);
  void start(); // parpadea con los parámetros configurados

  int32_t get_time();        // periodo activo (0 si no parpadea)
  int32_t get_duty();        // duty activo (0 apagada, 100 fija)
  int32_t get_config_time(); // periodo configurado
  int32_t get_config_duty(); // duty configurado
  bool is_active() const;    // nivel lógico actual
  Mode mode() const { return _mode; }

  void update();

private:
  uint8_t _pin;
  bool _activeLow;

  Mode _mode = Mode::OFF;
  bool _active = false;

  uint32_t _setTime = 0;
  uint8_t _setDuty = 0;

  uint32_t _periodMs = 0;
  uint32_t _onTimeMs = 0;
  uint8_t _duty = 0;

  uint32_t _phaseStart = 0;
  uint32_t _pulseMs = 0;

  void write(bool active);
};

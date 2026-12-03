#include "timed_output.h"

TimedOutput::TimedOutput(uint8_t pin, bool active_low)
    : _pin(pin), _activeLow(active_low) {}

void TimedOutput::write(bool active)
{
  _active = active;
  digitalWrite(_pin, (active != _activeLow) ? HIGH : LOW);
}

void TimedOutput::init()
{
  // Fijar el nivel inactivo antes de pasar a salida evita un pulso espurio.
  _mode = Mode::OFF;
  _periodMs = 0;
  _duty = 0;
  digitalWrite(_pin, _activeLow ? HIGH : LOW);
  pinMode(_pin, OUTPUT);
  write(false);
}

void TimedOutput::off()
{
  _mode = Mode::OFF;
  _periodMs = 0;
  _duty = 0;
  write(false);
}

void TimedOutput::on()
{
  _mode = Mode::ON;
  _periodMs = 0;
  _duty = 100;
  write(true);
}

void TimedOutput::pulse(uint32_t ms)
{
  if (ms == 0)
  {
    off();
    return;
  }
  _mode = Mode::PULSE;
  _periodMs = 0;
  _duty = 100;
  _pulseMs = ms;
  _phaseStart = millis();
  write(true);
}

void TimedOutput::blink(uint32_t periodMs, uint8_t dutyPercent)
{
  _setTime = periodMs;
  _setDuty = dutyPercent;

  if (periodMs == 0 || dutyPercent == 0)
  {
    off();
    return;
  }

  if (dutyPercent >= 100)
  {
    on();
    return;
  }

  _mode = Mode::BLINK;
  _periodMs = periodMs;
  _duty = dutyPercent;
  _onTimeMs = (_periodMs * _duty) / 100UL;

  // Cada (re)inicio del parpadeo empieza por la fase encendida.
  _phaseStart = millis();
  write(true);
}

void TimedOutput::set_time(uint32_t value)
{
  _setTime = value;
  if (_mode == Mode::BLINK)
    blink(_setTime, _setDuty);
}

void TimedOutput::set_duty(uint8_t value)
{
  _setDuty = value;
  if (_mode == Mode::BLINK)
    blink(_setTime, _setDuty);
}

void TimedOutput::start()
{
  blink(_setTime, _setDuty);
}

int32_t TimedOutput::get_time()
{
  return static_cast<int32_t>(_periodMs);
}

int32_t TimedOutput::get_duty()
{
  return _duty;
}

int32_t TimedOutput::get_config_time()
{
  return static_cast<int32_t>(_setTime);
}

int32_t TimedOutput::get_config_duty()
{
  return _setDuty;
}

bool TimedOutput::is_active() const
{
  return _active;
}

void TimedOutput::update()
{
  const uint32_t now = millis();

  switch (_mode)
  {
  case Mode::PULSE:
    if (now - _phaseStart >= _pulseMs)
      off();
    break;

  case Mode::BLINK:
  {
    const uint32_t interval = _active ? _onTimeMs : (_periodMs - _onTimeMs);
    if (now - _phaseStart >= interval)
    {
      _phaseStart = now;
      write(!_active);
    }
    break;
  }

  default:
    break;
  }
}

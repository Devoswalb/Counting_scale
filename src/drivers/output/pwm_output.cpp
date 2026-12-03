#include "pwm_output.h"

static constexpr uint8_t PWM_RESOLUTION_BITS = 10;
static constexpr uint32_t PWM_MAX_DUTY = (1UL << PWM_RESOLUTION_BITS) - 1;

PwmOutput::PwmOutput(uint8_t pin, uint32_t freqHz, bool active_low)
    : _pin(pin), _freqHz(freqHz), _activeLow(active_low) {}

bool PwmOutput::init()
{
  const bool ok = ledcAttach(_pin, _freqHz, PWM_RESOLUTION_BITS);
  set_level(0);
  return ok;
}

void PwmOutput::set_level(uint8_t percent)
{
  if (percent > 100)
    percent = 100;
  _level = percent;

  uint32_t duty = (PWM_MAX_DUTY * percent) / 100UL;
  if (_activeLow)
    duty = PWM_MAX_DUTY - duty;
  ledcWrite(_pin, duty);
}

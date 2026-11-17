#include "led_module.h"
#include "modules/console/console.h"
#include "drivers/led_pwm/led_pwm.h"
#include "config/pins.h"

namespace led
{
    static LedPWM leds[(uint8_t)LedId::COUNT] =
        {
            LedPWM(PIN_LED_ERROR), // ERROR
            LedPWM(PIN_LED_RUN)    // RUN
    };

    bool setDuty(uint8_t id, int32_t percent)
    {
        if (!LedHelper::isValid(id) || percent < 0 || percent > MAX_DUTY_PERCENT)
            return false;

        leds[id].set_duty(static_cast<uint8_t>(percent));
        return true;
    }

    bool setTime(uint8_t id, int32_t timeMs)
    {
        if (!LedHelper::isValid(id) || timeMs < 0 || timeMs > MAX_TIME_MS)
            return false;

        leds[id].set_time(timeMs);
        return true;
    }

    int32_t getTime(uint8_t id)
    {
        if (!LedHelper::isValid(id))
            return -1;

        return leds[id].get_time();
    }

    int32_t getDuty(uint8_t id)
    {
        if (!LedHelper::isValid(id))
            return -1;

        return leds[id].get_duty();
    }

    int32_t getConfigTime(uint8_t id)
    {
        if (!LedHelper::isValid(id))
            return -1;

        return leds[id].get_config_time();
    }

    int32_t getConfigDuty(uint8_t id)
    {
        if (!LedHelper::isValid(id))
            return -1;

        return leds[id].get_config_duty();
    }

    bool setState(uint8_t id, int32_t rawState)
    {
        if (!LedHelper::isValid(id) || rawState < 0 ||
            rawState > static_cast<int32_t>(StatusLedState::LED_ERROR))
            return false;


        StatusLedState state =
        static_cast<StatusLedState>(rawState);

        switch (state)
        {
        case StatusLedState::LED_OFF:
            leds[id].run_led(0, 0);
            break;

        case StatusLedState::LED_WARNING:
            leds[id].run_led(1000, 50);
            break;

        case StatusLedState::LED_ERROR:
            leds[id].run_led(200, 25);
            break;

        default:
            return false;
        }

        return true;
    }

    bool start(uint8_t id)
    {
        if (!LedHelper::isValid(id))
            return false;

        leds[id].start_led();
        return true;
    }

    bool stop(uint8_t id)
    {
        if (!LedHelper::isValid(id))
            return false;

        leds[id].run_led(0,0);
        return true;
    }

    

    void led_init(void)
    {
        for (uint8_t i = 0; i < static_cast<uint8_t>(LedId::COUNT); i++)
        {
            leds[i].init();
        }

        // led_err_set(ERR_LED_OFF);
        // led_run_set(RUN_LED_OFF);
    }

    void led_update(void){
        for (uint8_t i = 0; i < static_cast<uint8_t>(LedId::COUNT); i++)
    {
        leds[i].update();
    }
    }
}//namespace led

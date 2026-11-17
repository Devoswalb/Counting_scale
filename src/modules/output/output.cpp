#include "output.h"

#include "config/actuators.h"
#include "drivers/output/pwm_output.h"
#include "drivers/output/timed_output.h"

// Un actuador es una salida digital temporizada o una salida PWM, según la tabla.
struct Actuator
{
    TimedOutput *digital;
    PwmOutput *pwm;
    bool pwm_on;          // PWM: encendido (nivel aplicado) o apagado
    uint8_t pwm_duty;     // PWM: nivel configurado
};

static Actuator actuators[ACTUATOR_COUNT];

static bool is_pwm_def(uint8_t id)
{
    return ACTUATOR_TABLE[id].kind == ActuatorKind::PWM;
}

void output_init(void)
{
    for (uint8_t id = 0; id < ACTUATOR_COUNT; id++)
    {
        const ActuatorDef &def = ACTUATOR_TABLE[id];
        Actuator &a = actuators[id];

        // Los objetos se crean una sola vez; init() los deja apagados.
        if (def.kind == ActuatorKind::PWM)
        {
            if (!a.pwm)
                a.pwm = new PwmOutput(def.pin, def.pwm_freq, def.active_low);
            a.pwm->init();
            a.pwm_on = false;
        }
        else
        {
            if (!a.digital)
                a.digital = new TimedOutput(def.pin, def.active_low);
            a.digital->init();
        }
    }
}

void output_update(void)
{
    for (uint8_t id = 0; id < ACTUATOR_COUNT; id++)
    {
        if (actuators[id].digital)
            actuators[id].digital->update();
    }
}

uint8_t output_count(void)
{
    return ACTUATOR_COUNT;
}

bool output_valid(uint8_t id)
{
    return id < ACTUATOR_COUNT &&
           (actuators[id].digital != nullptr || actuators[id].pwm != nullptr);
}

bool output_is_pwm(uint8_t id)
{
    return id < ACTUATOR_COUNT && is_pwm_def(id);
}

const char *output_name(uint8_t id)
{
    return id < ACTUATOR_COUNT ? ACTUATOR_TABLE[id].name : "?";
}

bool output_set_state(uint8_t id, int32_t state)
{
    if (!output_valid(id) || (state != 0 && state != 1))
        return false;

    Actuator &a = actuators[id];
    if (a.pwm)
    {
        a.pwm_on = state == 1;
        a.pwm->set_level(a.pwm_on ? a.pwm_duty : 0);
    }
    else if (state == 1)
        a.digital->on();
    else
        a.digital->off();
    return true;
}

bool output_pulse(uint8_t id, int32_t ms)
{
    if (!output_valid(id) || output_is_pwm(id) || ms < 1 || ms > OUTPUT_MAX_TIME_MS)
        return false;

    actuators[id].digital->pulse(static_cast<uint32_t>(ms));
    return true;
}

bool output_set_time(uint8_t id, int32_t ms)
{
    if (!output_valid(id) || output_is_pwm(id) || ms < 0 || ms > OUTPUT_MAX_TIME_MS)
        return false;

    actuators[id].digital->set_time(static_cast<uint32_t>(ms));
    return true;
}

bool output_set_duty(uint8_t id, int32_t percent)
{
    if (!output_valid(id) || percent < 0 || percent > OUTPUT_MAX_DUTY)
        return false;

    Actuator &a = actuators[id];
    if (a.pwm)
    {
        a.pwm_duty = static_cast<uint8_t>(percent);
        if (a.pwm_on)
            a.pwm->set_level(a.pwm_duty);
    }
    else
    {
        a.digital->set_duty(static_cast<uint8_t>(percent));
    }
    return true;
}

bool output_start(uint8_t id)
{
    if (!output_valid(id))
        return false;

    if (output_is_pwm(id))
        return output_set_state(id, 1);

    actuators[id].digital->start();
    return true;
}

bool output_stop(uint8_t id)
{
    return output_set_state(id, 0);
}

int32_t output_get_state(uint8_t id)
{
    if (!output_valid(id))
        return -1;

    const Actuator &a = actuators[id];
    if (a.pwm)
        return a.pwm->level() > 0 ? 1 : 0;
    return a.digital->is_active() ? 1 : 0;
}

int32_t output_get_time(uint8_t id)
{
    if (!output_valid(id))
        return -1;
    return actuators[id].digital ? actuators[id].digital->get_config_time() : 0;
}

int32_t output_get_duty(uint8_t id)
{
    if (!output_valid(id))
        return -1;
    const Actuator &a = actuators[id];
    return a.pwm ? a.pwm_duty : a.digital->get_config_duty();
}

void output_all_off(void)
{
    for (uint8_t id = 0; id < ACTUATOR_COUNT; id++)
    {
        if (output_valid(id))
            output_set_state(id, 0);
    }
}

#include "stepper_driver.h"

#include <FastAccelStepper.h>

static FastAccelStepperEngine engine;
static bool engine_ready = false;
static FastAccelStepper *steppers[STEPPER_DRV_MAX];

static FastAccelStepper *get(uint8_t id)
{
    return id < STEPPER_DRV_MAX ? steppers[id] : nullptr;
}

bool stepper_drv_attach(uint8_t id, uint8_t step_pin, uint8_t dir_pin,
                        uint8_t enable_pin, uint16_t disable_delay_ms)
{
    if (id >= STEPPER_DRV_MAX)
        return false;

    if (!engine_ready)
    {
        engine.init();
        engine_ready = true;
    }

    FastAccelStepper *s = engine.stepperConnectToPin(step_pin);
    if (!s)
        return false;

    s->setDirectionPin(dir_pin);
    s->setEnablePin(enable_pin, true); // A4988: ENABLE activo en bajo
    s->setAutoEnable(true);
    s->setDelayToDisable(disable_delay_ms);
    steppers[id] = s;
    return true;
}

void stepper_drv_set_motion(uint8_t id, uint32_t speed_hz, uint32_t accel)
{
    FastAccelStepper *s = get(id);
    if (!s)
        return;
    s->setSpeedInHz(speed_hz);
    s->setAcceleration(static_cast<int32_t>(accel));
}

void stepper_drv_apply(uint8_t id)
{
    FastAccelStepper *s = get(id);
    if (s)
        s->applySpeedAcceleration();
}

bool stepper_drv_move(uint8_t id, int32_t delta)
{
    FastAccelStepper *s = get(id);
    return s && s->move(delta) == MoveResultCode::OK;
}

bool stepper_drv_move_to(uint8_t id, int32_t target)
{
    FastAccelStepper *s = get(id);
    return s && s->moveTo(target) == MoveResultCode::OK;
}

bool stepper_drv_run(uint8_t id, int8_t dir)
{
    FastAccelStepper *s = get(id);
    if (!s || (dir != 1 && dir != -1))
        return false;
    return (dir > 0 ? s->runForward() : s->runBackward()) == MoveResultCode::OK;
}

void stepper_drv_stop(uint8_t id)
{
    FastAccelStepper *s = get(id);
    if (s)
        s->stopMove();
}

void stepper_drv_force_stop(uint8_t id)
{
    FastAccelStepper *s = get(id);
    if (s)
        s->forceStop();
}

void stepper_drv_force_stop_at(uint8_t id, int32_t new_position)
{
    FastAccelStepper *s = get(id);
    if (s)
        s->forceStopAndNewPosition(new_position);
}

bool stepper_drv_is_running(uint8_t id)
{
    FastAccelStepper *s = get(id);
    return s && s->isRunning();
}

int32_t stepper_drv_position(uint8_t id)
{
    FastAccelStepper *s = get(id);
    return s ? s->getCurrentPosition() : 0;
}

void stepper_drv_set_position(uint8_t id, int32_t position)
{
    FastAccelStepper *s = get(id);
    if (s)
        s->setCurrentPosition(position);
}

int32_t stepper_drv_target(uint8_t id)
{
    FastAccelStepper *s = get(id);
    return s ? s->targetPos() : 0;
}

int32_t stepper_drv_speed_hz(uint8_t id)
{
    FastAccelStepper *s = get(id);
    return s ? s->getCurrentSpeedInMilliHz() / 1000 : 0;
}

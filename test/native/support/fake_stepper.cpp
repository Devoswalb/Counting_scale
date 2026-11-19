#include "fake_stepper.h"

#include <string.h>

FakeStepper fake_steppers[STEPPER_DRV_MAX];

static FakeStepper *get(uint8_t id)
{
    return id < STEPPER_DRV_MAX && fake_steppers[id].attached ? &fake_steppers[id] : nullptr;
}

void fake_stepper_reset(void)
{
    memset(fake_steppers, 0, sizeof(fake_steppers));
}

void fake_stepper_advance(uint8_t id, int32_t steps)
{
    FakeStepper *s = get(id);
    if (!s || !s->running)
        return;
    if (s->run_dir != 0)
    {
        s->position += s->run_dir * steps;
        return;
    }
    for (int32_t i = 0; i < steps && s->position != s->target; i++)
        s->position += s->target > s->position ? 1 : -1;
    if (s->position == s->target)
        s->running = false;
}

void fake_stepper_finish(uint8_t id)
{
    FakeStepper *s = get(id);
    if (!s)
        return;
    if (s->run_dir == 0)
        s->position = s->target;
    s->running = false;
    s->run_dir = 0;
}

bool stepper_drv_attach(uint8_t id, uint8_t, uint8_t, uint8_t, uint16_t)
{
    if (id >= STEPPER_DRV_MAX)
        return false;
    fake_steppers[id].attached = true;
    return true;
}

void stepper_drv_set_motion(uint8_t id, uint32_t speed_hz, uint32_t accel)
{
    if (FakeStepper *s = get(id))
    {
        s->speed = speed_hz;
        s->accel = accel;
    }
}

void stepper_drv_apply(uint8_t) {}

bool stepper_drv_move(uint8_t id, int32_t delta)
{
    FakeStepper *s = get(id);
    if (!s)
        return false;
    s->target = s->position + delta;
    s->run_dir = 0;
    s->running = delta != 0;
    return true;
}

bool stepper_drv_move_to(uint8_t id, int32_t target)
{
    FakeStepper *s = get(id);
    if (!s)
        return false;
    s->target = target;
    s->run_dir = 0;
    s->running = target != s->position;
    return true;
}

bool stepper_drv_run(uint8_t id, int8_t dir)
{
    FakeStepper *s = get(id);
    if (!s || (dir != 1 && dir != -1))
        return false;
    s->run_dir = dir;
    s->running = true;
    return true;
}

void stepper_drv_stop(uint8_t id)
{
    if (FakeStepper *s = get(id))
    {
        ++s->decel_stops;
        s->running = false;
        s->run_dir = 0;
        s->target = s->position;
    }
}

void stepper_drv_force_stop(uint8_t id)
{
    if (FakeStepper *s = get(id))
    {
        ++s->force_stops;
        s->running = false;
        s->run_dir = 0;
        s->target = s->position;
    }
}

void stepper_drv_force_stop_at(uint8_t id, int32_t new_position)
{
    if (FakeStepper *s = get(id))
    {
        ++s->force_stops;
        s->running = false;
        s->run_dir = 0;
        s->position = s->target = new_position;
    }
}

bool stepper_drv_is_running(uint8_t id)
{
    FakeStepper *s = get(id);
    return s && s->running;
}

int32_t stepper_drv_position(uint8_t id)
{
    FakeStepper *s = get(id);
    return s ? s->position : 0;
}

void stepper_drv_set_position(uint8_t id, int32_t position)
{
    if (FakeStepper *s = get(id))
        s->position = s->target = position;
}

int32_t stepper_drv_target(uint8_t id)
{
    FakeStepper *s = get(id);
    return s ? s->target : 0;
}

int32_t stepper_drv_speed_hz(uint8_t id)
{
    FakeStepper *s = get(id);
    if (!s || !s->running)
        return 0;
    const int32_t dir = s->run_dir != 0 ? s->run_dir : (s->target >= s->position ? 1 : -1);
    return dir * static_cast<int32_t>(s->speed);
}

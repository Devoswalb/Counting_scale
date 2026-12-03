#pragma once

#include <stdint.h>
#include "drivers/stepper/stepper_driver.h"

// Motor simulado para los tests nativos: implementa stepper_driver.h y deja
// que el test decida cuándo avanza o termina un movimiento.
struct FakeStepper
{
    bool attached;
    int32_t position;
    int32_t target;
    bool running;
    int8_t run_dir; // giro continuo: +1 / -1; 0 si es un movimiento a destino
    uint32_t speed;
    uint32_t accel;
    unsigned force_stops;
    unsigned decel_stops;
};

extern FakeStepper fake_steppers[STEPPER_DRV_MAX];

void fake_stepper_reset(void);
void fake_stepper_advance(uint8_t id, int32_t steps); // avanza hacia el destino
void fake_stepper_finish(uint8_t id);                 // llega al destino y se para

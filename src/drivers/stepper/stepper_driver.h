#pragma once

#include <stdint.h>
#include <stdbool.h>

// Capa mínima sobre la librería de pasos (FastAccelStepper en el ESP32).
// Es lo único que conoce la librería: en los tests nativos se sustituye por
// un motor simulado (test/native/support/fake_stepper.cpp).
//
// Unidades: posición en pasos, velocidad en pasos/s, aceleración en pasos/s².

#define STEPPER_DRV_MAX 2

// Conecta el motor `id` a sus pines. El ENABLE (activo en bajo) puede ser
// compartido; se activa solo mientras el motor se mueve y se desactiva
// `disable_delay_ms` después del último paso.
bool stepper_drv_attach(uint8_t id, uint8_t step_pin, uint8_t dir_pin,
                        uint8_t enable_pin, uint16_t disable_delay_ms);

// Velocidad máxima y aceleración para los próximos movimientos.
void stepper_drv_set_motion(uint8_t id, uint32_t speed_hz, uint32_t accel);
// Aplica set_motion al movimiento en curso.
void stepper_drv_apply(uint8_t id);

bool stepper_drv_move(uint8_t id, int32_t delta);     // relativo
bool stepper_drv_move_to(uint8_t id, int32_t target); // absoluto
bool stepper_drv_run(uint8_t id, int8_t dir);         // continuo, dir = +1 / -1

void stepper_drv_stop(uint8_t id);                         // con deceleración
void stepper_drv_force_stop(uint8_t id);                   // inmediato, conserva la cuenta
void stepper_drv_force_stop_at(uint8_t id, int32_t new_position); // inmediato + nueva posición

bool stepper_drv_is_running(uint8_t id);
int32_t stepper_drv_position(uint8_t id);
void stepper_drv_set_position(uint8_t id, int32_t position); // solo en reposo
int32_t stepper_drv_target(uint8_t id);
int32_t stepper_drv_speed_hz(uint8_t id); // velocidad actual con signo

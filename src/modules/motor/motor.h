#pragma once

#include <stdint.h>
#include <stdbool.h>

// Motores paso a paso de config/motors.h, direccionados por índice (0..1).
//
// Posición en pasos. Cada movimiento usa la velocidad (pasos/s) y la
// aceleración (pasos/s²) configuradas en ese momento.
//
// Final de carrera (si el motor tiene uno): marca el origen en el homing.
// Fuera del homing, si se activa mientras el motor avanza hacia él, el motor
// se detiene en seco (protección de fin de recorrido). Alejarse está permitido.
//
// Todas las funciones validan id y valores y devuelven false sin mover nada
// si algo no es válido. Las lecturas devuelven 0 con un id inválido.

enum class MotorState : uint8_t
{
    IDLE = 0,
    MOVING,  // hacia un destino (POS / MOVE)
    RUNNING, // giro continuo (RUN)
    HOMING   // buscando el final de carrera
};

void motor_init(void);   // requiere sensor_init()
void motor_update(void); // después de sensor_update()

uint8_t motor_count(void);
bool motor_valid(uint8_t id);
const char *motor_name(uint8_t id);
const char *motor_state_name(MotorState state);

bool motor_set_speed(uint8_t id, int32_t steps_per_s); // 1..MOTOR_MAX_SPEED
bool motor_set_accel(uint8_t id, int32_t steps_per_s2); // 1..MOTOR_MAX_ACCEL
int32_t motor_get_speed(uint8_t id);
int32_t motor_get_accel(uint8_t id);

bool motor_move_to(uint8_t id, int32_t position); // absoluto, ±MOTOR_POS_LIMIT
bool motor_move(uint8_t id, int32_t delta);       // relativo
bool motor_run(uint8_t id, int32_t dir);          // +1 / -1 continuo; 0 = parar con rampa
bool motor_stop(uint8_t id);                      // parar con rampa

// Homing: busca el final de carrera en la dirección `dir` (+1 / -1) a una
// velocidad máxima de MOTOR_HOME_MAX_SPEED; al encontrarlo, posición = 0.
bool motor_home(uint8_t id, int32_t dir);
// Fija la posición actual sin moverse (solo en reposo); cuenta como referencia.
bool motor_set_origin(uint8_t id, int32_t position);

MotorState motor_get_state(uint8_t id);
int32_t motor_get_position(uint8_t id);
int32_t motor_get_target(uint8_t id);
int32_t motor_get_current_speed(uint8_t id); // pasos/s con signo
bool motor_is_homed(uint8_t id);             // tiene referencia (homing u ORIGIN)
int8_t motor_get_home_dir(uint8_t id);
bool motor_set_home_dir(uint8_t id, int32_t dir);
bool motor_limit_active(uint8_t id);

// Estado seguro: todos los motores detenidos en seco.
void motor_stop_all(void);

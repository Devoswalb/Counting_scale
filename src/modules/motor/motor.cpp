#include "motor.h"

#include "config/motors.h"
#include "drivers/stepper/stepper_driver.h"
#include "modules/console/console.h"
#include "modules/sensor/sensor.h"

static_assert(MOTOR_COUNT <= STEPPER_DRV_MAX, "El driver admite como máximo STEPPER_DRV_MAX motores");

struct Motor
{
    bool ready;
    uint32_t speed;
    uint32_t accel;
    int8_t home_dir;  // dirección en la que está el final de carrera
    int8_t motion_dir; // dirección del movimiento en curso (+1 / -1 / 0)
    MotorState state;
    bool homed;
};

static Motor motors[MOTOR_COUNT];

//------------------------------------------------------------
// Auxiliares
//------------------------------------------------------------

static bool has_limit(uint8_t id)
{
    const int8_t s = MOTOR_TABLE[id].limit_sensor;
    return s != MOTOR_NO_LIMIT && sensor_valid(static_cast<uint8_t>(s));
}

static bool limit_active(uint8_t id)
{
    return has_limit(id) && sensor_get_state(static_cast<uint8_t>(MOTOR_TABLE[id].limit_sensor)) == 1;
}

static bool pos_ok(int32_t p)
{
    return p >= -MOTOR_POS_LIMIT && p <= MOTOR_POS_LIMIT;
}

// Rechaza moverse hacia un final de carrera ya activado.
static bool blocked_by_limit(uint8_t id, int8_t dir)
{
    if (dir != 0 && dir == motors[id].home_dir && limit_active(id))
    {
        Console_Print(MSG_ERR, "MOTOR %u: limit switch active", static_cast<unsigned>(id));
        return true;
    }
    return false;
}

static void apply_motion(uint8_t id, uint32_t speed)
{
    stepper_drv_set_motion(id, speed, motors[id].accel);
}

static bool start_move_to(uint8_t id, int32_t target)
{
    const int32_t pos = stepper_drv_position(id);
    const int8_t dir = target > pos ? 1 : (target < pos ? -1 : 0);
    if (blocked_by_limit(id, dir))
        return false;

    apply_motion(id, motors[id].speed);
    if (!stepper_drv_move_to(id, target))
        return false;

    motors[id].motion_dir = dir;
    motors[id].state = dir != 0 ? MotorState::MOVING : MotorState::IDLE;
    return true;
}

//------------------------------------------------------------
// Ciclo
//------------------------------------------------------------

void motor_init(void)
{
    for (uint8_t id = 0; id < MOTOR_COUNT; id++)
    {
        const MotorDef &def = MOTOR_TABLE[id];
        Motor &m = motors[id];
        m = Motor();
        m.speed = 800;
        m.accel = 2000;
        m.home_dir = -1;
        m.ready = stepper_drv_attach(id, def.step_pin, def.dir_pin,
                                     PIN_MOTOR_ENABLE, MOTOR_DISABLE_DELAY_MS);
        if (!m.ready)
        {
            Console_Print(MSG_ERR, "MOTOR %u: driver init failed", static_cast<unsigned>(id));
            continue;
        }
        if (def.limit_sensor != MOTOR_NO_LIMIT && !has_limit(id))
            Console_Print(MSG_ERR, "MOTOR %u: limit sensor %d not found",
                          static_cast<unsigned>(id), def.limit_sensor);
        apply_motion(id, m.speed);
    }
}

void motor_update(void)
{
    for (uint8_t id = 0; id < MOTOR_COUNT; id++)
    {
        Motor &m = motors[id];
        if (!m.ready || m.state == MotorState::IDLE)
            continue;

        const bool running = stepper_drv_is_running(id);
        const bool limit = limit_active(id);

        if (m.state == MotorState::HOMING)
        {
            if (limit)
            {
                stepper_drv_force_stop_at(id, 0);
                m.state = MotorState::IDLE;
                m.motion_dir = 0;
                m.homed = true;
                apply_motion(id, m.speed);
                Console_Print(MSG_LOG, "MOTOR %u homed", static_cast<unsigned>(id));
            }
            else if (!running)
            {
                m.state = MotorState::IDLE;
                m.motion_dir = 0;
                apply_motion(id, m.speed);
                Console_Print(MSG_ERR, "MOTOR %u: HOME failed, limit not found in %ld steps",
                              static_cast<unsigned>(id), static_cast<long>(MOTOR_HOME_MAX_STEPS));
            }
            continue;
        }

        // Protección de fin de recorrido: solo al avanzar hacia el final de carrera.
        if (limit && m.motion_dir == m.home_dir)
        {
            stepper_drv_force_stop(id);
            m.state = MotorState::IDLE;
            m.motion_dir = 0;
            Console_Print(MSG_ERR, "MOTOR %u: stopped at limit switch (POS=%ld)",
                          static_cast<unsigned>(id), static_cast<long>(stepper_drv_position(id)));
            continue;
        }

        if (!running)
        {
            m.state = MotorState::IDLE;
            m.motion_dir = 0;
        }
    }
}

//------------------------------------------------------------
// API
//------------------------------------------------------------

uint8_t motor_count(void)
{
    return MOTOR_COUNT;
}

bool motor_valid(uint8_t id)
{
    return id < MOTOR_COUNT && motors[id].ready;
}

const char *motor_name(uint8_t id)
{
    return id < MOTOR_COUNT ? MOTOR_TABLE[id].name : "?";
}

const char *motor_state_name(MotorState state)
{
    switch (state)
    {
    case MotorState::IDLE:
        return "IDLE";
    case MotorState::MOVING:
        return "MOVING";
    case MotorState::RUNNING:
        return "RUNNING";
    case MotorState::HOMING:
        return "HOMING";
    default:
        return "?";
    }
}

bool motor_set_speed(uint8_t id, int32_t v)
{
    if (!motor_valid(id) || v < 1 || v > MOTOR_MAX_SPEED)
        return false;
    motors[id].speed = static_cast<uint32_t>(v);
    if (motors[id].state == MotorState::MOVING || motors[id].state == MotorState::RUNNING)
    {
        apply_motion(id, motors[id].speed);
        stepper_drv_apply(id);
    }
    return true;
}

bool motor_set_accel(uint8_t id, int32_t v)
{
    if (!motor_valid(id) || v < 1 || v > MOTOR_MAX_ACCEL)
        return false;
    motors[id].accel = static_cast<uint32_t>(v);
    if (motors[id].state == MotorState::MOVING || motors[id].state == MotorState::RUNNING)
    {
        apply_motion(id, motors[id].speed);
        stepper_drv_apply(id);
    }
    return true;
}

int32_t motor_get_speed(uint8_t id)
{
    return motor_valid(id) ? static_cast<int32_t>(motors[id].speed) : 0;
}

int32_t motor_get_accel(uint8_t id)
{
    return motor_valid(id) ? static_cast<int32_t>(motors[id].accel) : 0;
}

bool motor_move_to(uint8_t id, int32_t position)
{
    if (!motor_valid(id) || !pos_ok(position) || motors[id].state == MotorState::HOMING)
        return false;
    return start_move_to(id, position);
}

bool motor_move(uint8_t id, int32_t delta)
{
    if (!motor_valid(id) || motors[id].state == MotorState::HOMING)
        return false;
    // Relativo al destino en curso, para encadenar MOVE sin perder pasos.
    const int32_t base = motors[id].state == MotorState::MOVING ? stepper_drv_target(id)
                                                                : stepper_drv_position(id);
    const int64_t target = static_cast<int64_t>(base) + delta;
    if (target < -MOTOR_POS_LIMIT || target > MOTOR_POS_LIMIT)
        return false;
    return start_move_to(id, static_cast<int32_t>(target));
}

bool motor_run(uint8_t id, int32_t dir)
{
    if (!motor_valid(id) || dir < -1 || dir > 1 || motors[id].state == MotorState::HOMING)
        return false;
    if (dir == 0)
        return motor_stop(id);
    if (blocked_by_limit(id, static_cast<int8_t>(dir)))
        return false;

    apply_motion(id, motors[id].speed);
    if (!stepper_drv_run(id, static_cast<int8_t>(dir)))
        return false;
    motors[id].motion_dir = static_cast<int8_t>(dir);
    motors[id].state = MotorState::RUNNING;
    return true;
}

bool motor_stop(uint8_t id)
{
    if (!motor_valid(id))
        return false;
    if (motors[id].state == MotorState::HOMING)
    {
        // Abortar el homing: el motor queda sin referencia.
        stepper_drv_force_stop(id);
        motors[id].state = MotorState::IDLE;
        motors[id].motion_dir = 0;
        apply_motion(id, motors[id].speed);
        return true;
    }
    stepper_drv_stop(id); // la rampa termina; motor_update pasa a IDLE al parar
    return true;
}

bool motor_home(uint8_t id, int32_t dir)
{
    if (!motor_valid(id) || (dir != 1 && dir != -1))
        return false;
    if (!has_limit(id))
    {
        Console_Print(MSG_ERR, "MOTOR %u has no limit switch", static_cast<unsigned>(id));
        return false;
    }
    if (motors[id].state != MotorState::IDLE)
    {
        Console_Print(MSG_ERR, "MOTOR %u busy", static_cast<unsigned>(id));
        return false;
    }

    Motor &m = motors[id];
    m.home_dir = static_cast<int8_t>(dir);
    m.homed = false;

    if (limit_active(id))
    {
        // Ya está sobre el final de carrera: es el origen.
        stepper_drv_set_position(id, 0);
        m.homed = true;
        Console_Print(MSG_LOG, "MOTOR %u homed", static_cast<unsigned>(id));
        return true;
    }

    const uint32_t home_speed = m.speed < static_cast<uint32_t>(MOTOR_HOME_MAX_SPEED)
                                    ? m.speed
                                    : static_cast<uint32_t>(MOTOR_HOME_MAX_SPEED);
    apply_motion(id, home_speed);
    if (!stepper_drv_move(id, dir * MOTOR_HOME_MAX_STEPS))
    {
        apply_motion(id, m.speed);
        return false;
    }
    m.motion_dir = static_cast<int8_t>(dir);
    m.state = MotorState::HOMING;
    return true;
}

bool motor_set_origin(uint8_t id, int32_t position)
{
    if (!motor_valid(id) || !pos_ok(position) || motors[id].state != MotorState::IDLE)
        return false;
    stepper_drv_set_position(id, position);
    motors[id].homed = true;
    return true;
}

MotorState motor_get_state(uint8_t id)
{
    return motor_valid(id) ? motors[id].state : MotorState::IDLE;
}

int32_t motor_get_position(uint8_t id)
{
    return motor_valid(id) ? stepper_drv_position(id) : 0;
}

int32_t motor_get_target(uint8_t id)
{
    if (!motor_valid(id))
        return 0;
    return motors[id].state == MotorState::MOVING ? stepper_drv_target(id) : stepper_drv_position(id);
}

int32_t motor_get_current_speed(uint8_t id)
{
    return motor_valid(id) ? stepper_drv_speed_hz(id) : 0;
}

bool motor_is_homed(uint8_t id)
{
    return motor_valid(id) && motors[id].homed;
}

int8_t motor_get_home_dir(uint8_t id)
{
    return motor_valid(id) ? motors[id].home_dir : 0;
}

bool motor_set_home_dir(uint8_t id, int32_t dir)
{
    if (!motor_valid(id) || (dir != 1 && dir != -1))
        return false;
    motors[id].home_dir = static_cast<int8_t>(dir);
    return true;
}

bool motor_limit_active(uint8_t id)
{
    return motor_valid(id) && limit_active(id);
}

void motor_stop_all(void)
{
    for (uint8_t id = 0; id < MOTOR_COUNT; id++)
    {
        Motor &m = motors[id];
        if (!m.ready)
            continue;
        stepper_drv_force_stop(id);
        // Un homing interrumpido deja el motor sin referencia (homed ya es false).
        m.state = MotorState::IDLE;
        m.motion_dir = 0;
        apply_motion(id, m.speed);
    }
}

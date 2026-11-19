#include "domain_motor.h"

#include "config/machine_config.h"
#include "modules/console/console.h"
#include "modules/motor/motor.h"
#include "modules/persistence/persistence.h"

static void print_summary(uint8_t id)
{
    Console_Print(MSG_NONE, "MOTOR %u %s %s POS=%ld TARGET=%ld SPEED=%ld ACCEL=%ld HOMED=%d LIMIT=%d HOME_DIR=%d",
                  static_cast<unsigned>(id), motor_name(id),
                  motor_state_name(motor_get_state(id)),
                  static_cast<long>(motor_get_position(id)),
                  static_cast<long>(motor_get_target(id)),
                  static_cast<long>(motor_get_speed(id)),
                  static_cast<long>(motor_get_accel(id)),
                  motor_is_homed(id) ? 1 : 0,
                  motor_limit_active(id) ? 1 : 0,
                  motor_get_home_dir(id));
}

static void save_motor(uint8_t id)
{
    MachineConfig *cfg = machine_config_edit();
    cfg->motor[id].speed = static_cast<uint32_t>(motor_get_speed(id));
    cfg->motor[id].accel = static_cast<uint32_t>(motor_get_accel(id));
    cfg->motor[id].home_dir = motor_get_home_dir(id);
    machine_config_mark_dirty();
    machine_config_save();
}

static void handle_set(const Event &evt)
{
    bool ok;
    switch (evt.param)
    {
    case PARAM_SPEED:
        ok = motor_set_speed(evt.id, evt.value);
        break;
    case PARAM_ACCEL:
        ok = motor_set_accel(evt.id, evt.value);
        break;
    case PARAM_POS:
        ok = motor_move_to(evt.id, evt.value);
        break;
    case PARAM_MOVE:
        ok = motor_move(evt.id, evt.value);
        break;
    case PARAM_RUN:
        ok = motor_run(evt.id, evt.value);
        break;
    case PARAM_HOME:
        ok = motor_home(evt.id, evt.value);
        break;
    case PARAM_ORIGIN:
        ok = motor_set_origin(evt.id, evt.value);
        break;
    default:
        Console_Print(MSG_ERR, "MOTOR: parameter is read-only");
        return;
    }

    // El módulo ya informa de las causas concretas (final de carrera, ocupado...).
    if (!ok)
        Console_Print(MSG_ERR, "MOTOR %u: command rejected (state %s)",
                      static_cast<unsigned>(evt.id), motor_state_name(motor_get_state(evt.id)));
}

void machine_motor_handle(const Event &evt)
{
    if (!motor_valid(evt.id))
    {
        Console_Print(MSG_ERR, "MOTOR %u does not exist", static_cast<unsigned>(evt.id));
        return;
    }

    switch (evt.type)
    {
    case EVT_SET:
        handle_set(evt);
        break;
    case EVT_START:
        if (!motor_run(evt.id, 1))
            Console_Print(MSG_ERR, "MOTOR %u: START rejected", static_cast<unsigned>(evt.id));
        break;
    case EVT_STOP:
        motor_stop(evt.id);
        break;
    case EVT_GET:
        print_summary(evt.id);
        break;
    case EVT_SAVE:
        save_motor(evt.id);
        break;
    default:
        Console_Print(MSG_ERR, "MOTOR: command not supported");
        break;
    }
}

static bool motor_get(uint8_t id, ParamType param, int32_t *out)
{
    if (!motor_valid(id))
        return false;

    switch (param)
    {
    case PARAM_POS:
        *out = motor_get_position(id);
        return true;
    case PARAM_SPEED:
        *out = motor_get_speed(id);
        return true;
    case PARAM_ACCEL:
        *out = motor_get_accel(id);
        return true;
    case PARAM_STATE:
        *out = static_cast<int32_t>(motor_get_state(id));
        return true;
    case PARAM_HOME:
        *out = motor_get_home_dir(id);
        return true;
    default:
        return false;
    }
}

static void motor_safe_stop(void)
{
    motor_stop_all();
}

static const DomainOps MOTOR_OPS = {machine_motor_handle, motor_get, motor_safe_stop};

const DomainOps *domain_motor_ops(void)
{
    return &MOTOR_OPS;
}

void domain_motor_init(void)
{
    const MachineConfig *cfg = machine_config_get();

    for (uint8_t id = 0; id < CONFIG_MOTOR_COUNT; id++)
    {
        if (!motor_set_speed(id, static_cast<int32_t>(cfg->motor[id].speed)) ||
            !motor_set_accel(id, static_cast<int32_t>(cfg->motor[id].accel)) ||
            !motor_set_home_dir(id, cfg->motor[id].home_dir))
            Console_Print(MSG_ERR, "MOTOR %u: invalid stored config", static_cast<unsigned>(id));
    }
}

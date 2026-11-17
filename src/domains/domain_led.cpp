#include <stddef.h>

#include "domain_led.h"
#include "config/machine_config.h"
#include "modules/console/console.h"
#include "modules/led/led_module.h"
#include "modules/persistence/persistence.h"

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))

static_assert(CONFIG_LED_COUNT == static_cast<uint8_t>(led::LedId::COUNT),
              "CONFIG_LED_COUNT debe coincidir con led::LedId::COUNT");

static void led_getTime(const Event &evt);
static void led_saveTime(const Event &evt);
static void led_saveCurrent(const Event &evt);
static void led_setDuty(const Event &evt);
static void led_setState(const Event &evt);
static void led_setTime(const Event &evt);
static void led_start(const Event &evt);
static void led_stop(const Event &evt);

static const LedCommandEntry ledCmdTable[] =
    {
        {EVT_SAVE, PARAM_TIME, led_saveTime},
        {EVT_SAVE, PARAM_UNKNOW, led_saveCurrent},
        {EVT_SET, PARAM_DUTY, led_setDuty},
        {EVT_SET, PARAM_TIME, led_setTime},
        {EVT_SET, PARAM_STATE, led_setState},
        {EVT_GET, PARAM_TIME, led_getTime},
        {EVT_START, PARAM_UNKNOW, led_start},
        {EVT_STOP, PARAM_UNKNOW, led_stop},
};

void machine_led_handle(const Event &evt)
{
    for (size_t i = 0; i < ARRAY_SIZE(ledCmdTable); i++)
    {
        if (ledCmdTable[i].type == evt.type &&
            ledCmdTable[i].param == evt.param)
        {
            ledCmdTable[i].handler(evt);
            return;
        }
    }

    Console_Print(MSG_ERR,
                  "LED: Command not supported in module(type=%d param=%d)\n",
                  evt.type,
                  evt.param);
}

//----------------------------------
//--------DOMAIN OPERATIONS---------
//----------------------------------

static bool led_get(uint8_t id, ParamType param, int32_t *out)
{
    int32_t value;
    switch (param)
    {
    case PARAM_TIME:
        value = led::getConfigTime(id);
        break;
    case PARAM_DUTY:
        value = led::getConfigDuty(id);
        break;
    default:
        return false;
    }

    if (value < 0)
        return false;

    *out = value;
    return true;
}

static void led_safe_stop(void)
{
    for (uint8_t id = 0; id < static_cast<uint8_t>(led::LedId::COUNT); id++)
        led::stop(id);
}

static const DomainOps LED_OPS = {machine_led_handle, led_get, led_safe_stop};

const DomainOps *domain_led_ops(void)
{
    return &LED_OPS;
}

void domain_led_init(void)
{
    const MachineConfig *cfg = machine_config_get();

    for (uint8_t id = 0; id < CONFIG_LED_COUNT; id++)
    {
        if (!led::setTime(id, cfg->led[id].time_ms) ||
            !led::setDuty(id, cfg->led[id].duty))
            Console_Print(MSG_ERR, "LED %u: invalid stored config", static_cast<unsigned>(id));
    }
}

//----------------------------------
//--------COMMAND FUNCTIONS---------
//----------------------------------

// Copia en la configuración los valores configurados del LED y la guarda.
static void persist_led(uint8_t id)
{
    MachineConfig *cfg = machine_config_edit();
    cfg->led[id].time_ms = static_cast<uint16_t>(led::getConfigTime(id));
    cfg->led[id].duty = static_cast<uint8_t>(led::getConfigDuty(id));
    machine_config_mark_dirty();
    machine_config_save();
}

static void led_setDuty(const Event &evt)
{
    if (!led::setDuty(evt.id, evt.value))
    {
        Console_Print(MSG_ERR, "LED setDuty failed\n");
    }
}

static void led_saveTime(const Event &evt)
{
    if (!led::setTime(evt.id, evt.value))
    {
        Console_Print(MSG_ERR, "LED saveTime failed\n");
        return;
    }
    persist_led(evt.id);
}

static void led_saveCurrent(const Event &evt)
{
    if (!led::LedHelper::isValid(evt.id))
    {
        Console_Print(MSG_ERR, "LED save failed\n");
        return;
    }
    persist_led(evt.id);
}

static void led_setTime(const Event &evt)
{
    if (!led::setTime(evt.id, evt.value))
    {
        Console_Print(MSG_ERR, "LED setTime failed\n");
    }
}

static void led_setState(const Event &evt)
{

    if (evt.id >= static_cast<uint8_t>(led::LedId::COUNT))
        return;

    led::setState(evt.id, evt.value);
}

static void led_start(const Event &evt)
{

    if (evt.id >= static_cast<uint8_t>(led::LedId::COUNT))
        return;

    led::start(evt.id);
}

static void led_stop(const Event &evt)
{

    if (evt.id >= static_cast<uint8_t>(led::LedId::COUNT))
        return;

    led::stop(evt.id);
}

static void led_getTime(const Event &evt)
{
    Console_Print(MSG_LOG,
                  "LED %d time-> %ld",
                  evt.id, static_cast<long>(led::getTime(evt.id)));
}

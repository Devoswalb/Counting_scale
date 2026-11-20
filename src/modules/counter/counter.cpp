#include "counter.h"

#include "modules/sensor/sensor.h"

typedef struct
{
    int8_t input;     // sensor o COUNTER_NO_INPUT
    int32_t value;    // cuenta
    int32_t last;     // último recuento leído del sensor
    bool running;
} Counter;

static Counter counters[COUNTER_COUNT];

void counter_init(void)
{
    for (Counter &c : counters)
        c = {COUNTER_NO_INPUT, 0, 0, true};
}

void counter_update(void)
{
    for (Counter &c : counters)
    {
        if (c.input == COUNTER_NO_INPUT)
            continue;
        const int32_t now = sensor_get_count(static_cast<uint8_t>(c.input));
        if (now < 0)
            continue;
        // Si alguien puso a cero el recuento del sensor (SET SENSOR n COUNT),
        // solo se reajusta la referencia.
        if (now > c.last && c.running)
        {
            const int32_t delta = now - c.last;
            c.value = (c.value > SENSOR_LIMIT - delta) ? SENSOR_LIMIT : c.value + delta;
        }
        c.last = now;
    }
}

bool counter_valid(uint8_t id)
{
    return id < COUNTER_COUNT;
}

bool counter_assign(uint8_t id, int8_t input)
{
    if (!counter_valid(id) || (input != COUNTER_NO_INPUT && !sensor_valid(static_cast<uint8_t>(input))))
        return false;
    Counter &c = counters[id];
    c.input = input;
    c.value = 0;
    c.last = input == COUNTER_NO_INPUT ? 0 : sensor_get_count(static_cast<uint8_t>(input));
    return true;
}

int8_t counter_input(uint8_t id)
{
    return counter_valid(id) ? counters[id].input : COUNTER_NO_INPUT;
}

int32_t counter_value(uint8_t id)
{
    return counter_valid(id) ? counters[id].value : 0;
}

bool counter_set_value(uint8_t id, int32_t value)
{
    if (!counter_valid(id) || value < 0 || value > SENSOR_LIMIT)
        return false;
    counters[id].value = value;
    return true;
}

void counter_set_running(uint8_t id, bool running)
{
    if (counter_valid(id))
        counters[id].running = running;
}

bool counter_running(uint8_t id)
{
    return counter_valid(id) && counters[id].running;
}

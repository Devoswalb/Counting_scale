#include "counter.h"

#include <Arduino.h>
#include "modules/sensor/sensor.h"

#define RATE_SAMPLES (COUNTER_RATE_WINDOW_MS / COUNTER_RATE_STEP_MS)
#define RATE_MIN_SPAN_MS 1000 // por debajo, el ritmo no es fiable: 0

typedef struct
{
    uint32_t t;
    int32_t value;
} RateSample;

typedef struct
{
    int8_t input;     // sensor o COUNTER_NO_INPUT
    int32_t value;    // cuenta
    int32_t last;     // último recuento leído del sensor
    bool running;
    RateSample samples[RATE_SAMPLES]; // anillo para el ritmo
    uint8_t head;     // próxima posición a escribir
    uint8_t used;     // muestras válidas
} Counter;

static Counter counters[COUNTER_COUNT];
static uint32_t last_update_ms = 0;

static void rate_reset(Counter &c)
{
    c.head = 0;
    c.used = 0;
}

static const RateSample &oldest(const Counter &c)
{
    return c.samples[(c.head + RATE_SAMPLES - c.used) % RATE_SAMPLES];
}

static const RateSample &newest(const Counter &c)
{
    return c.samples[(c.head + RATE_SAMPLES - 1) % RATE_SAMPLES];
}

static void rate_sample(Counter &c, uint32_t now)
{
    if (c.used > 0 && now - newest(c).t < COUNTER_RATE_STEP_MS)
        return;
    c.samples[c.head] = {now, c.value};
    c.head = static_cast<uint8_t>((c.head + 1) % RATE_SAMPLES);
    if (c.used < RATE_SAMPLES)
        c.used++;
}

void counter_init(void)
{
    for (Counter &c : counters)
    {
        c.input = COUNTER_NO_INPUT;
        c.value = 0;
        c.last = 0;
        c.running = true;
        rate_reset(c);
    }
}

void counter_update(void)
{
    const uint32_t now = millis();
    last_update_ms = now;
    for (Counter &c : counters)
    {
        if (c.input == COUNTER_NO_INPUT)
            continue;
        const int32_t count = sensor_get_count(static_cast<uint8_t>(c.input));
        if (count < 0)
            continue;
        // Si alguien puso a cero el recuento del sensor (SET SENSOR n COUNT),
        // solo se reajusta la referencia.
        if (count > c.last && c.running)
        {
            const int32_t delta = count - c.last;
            c.value = (c.value > SENSOR_LIMIT - delta) ? SENSOR_LIMIT : c.value + delta;
        }
        c.last = count;
        rate_sample(c, now);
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
    rate_reset(c);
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
    rate_reset(counters[id]);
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

int32_t counter_rate(uint8_t id)
{
    if (!counter_valid(id))
        return 0;
    const Counter &c = counters[id];
    if (c.input == COUNTER_NO_INPUT || c.used == 0)
        return 0;
    const RateSample &first = oldest(c);
    const uint32_t span = last_update_ms - first.t;
    const int32_t delta = c.value - first.value;
    if (span < RATE_MIN_SPAN_MS || delta <= 0)
        return 0;
    return static_cast<int32_t>(static_cast<int64_t>(delta) * 60000 / span);
}

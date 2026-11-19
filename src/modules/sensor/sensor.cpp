#include "sensor.h"

#include <Arduino.h>
#include "config/sensors.h"
#include "modules/console/console.h"

#define SENSOR_ANALOG_PERIOD_MS 20 // periodo de muestreo analógico
#define SENSOR_EMA_SHIFT 2         // filtro: cada muestra aporta 1/4

struct SensorState
{
    bool ready;

    // DIGITAL: antirrebote
    uint8_t raw;            // última lectura cruda (nivel lógico)
    uint32_t raw_since;     // instante del último cambio crudo

    // ANALOG
    int32_t ema_mv_x16;     // mV filtrados, en 1/16 de mV
    uint32_t last_sample;

    // Común
    uint8_t state;          // STATE actual
    int32_t count;
    bool monitor;
    int32_t low;
    int32_t high;
};

static SensorState sensors[SENSOR_COUNT];

//------------------------------------------------------------
// Lectura
//------------------------------------------------------------

static uint8_t read_digital(const SensorDef &def)
{
    const uint8_t level = digitalRead(def.pin) == HIGH ? 1 : 0;
    return def.active_low ? !level : level;
}

static int32_t scale(const SensorDef &def, int32_t mv)
{
    if (def.in_max_mv == def.in_min_mv)
        return def.out_min;

    if (mv < def.in_min_mv)
        mv = def.in_min_mv;
    if (mv > def.in_max_mv)
        mv = def.in_max_mv;

    const int64_t span_in = static_cast<int64_t>(def.in_max_mv) - def.in_min_mv;
    const int64_t span_out = static_cast<int64_t>(def.out_max) - def.out_min;
    return static_cast<int32_t>(def.out_min + (static_cast<int64_t>(mv) - def.in_min_mv) * span_out / span_in);
}

static void set_state(uint8_t id, uint8_t next)
{
    SensorState &s = sensors[id];
    if (next == s.state)
        return;

    s.state = next;
    if (next && s.count < SENSOR_LIMIT)
        s.count++;

    if (s.monitor)
    {
        if (SENSOR_TABLE[id].kind == SensorKind::ANALOG_IN)
            Console_Print(MSG_NONE, "SENSOR %u %s -> %u (VALUE=%ld%s COUNT=%ld)",
                          static_cast<unsigned>(id), SENSOR_TABLE[id].name,
                          static_cast<unsigned>(next), static_cast<long>(sensor_get_value(id)),
                          SENSOR_TABLE[id].unit, static_cast<long>(s.count));
        else
            Console_Print(MSG_NONE, "SENSOR %u %s -> %u (COUNT=%ld)",
                          static_cast<unsigned>(id), SENSOR_TABLE[id].name,
                          static_cast<unsigned>(next), static_cast<long>(s.count));
    }
}

static void update_analog_state(uint8_t id)
{
    SensorState &s = sensors[id];
    const int32_t value = sensor_get_value(id);

    if (!s.state && value >= s.high)
        set_state(id, 1);
    else if (s.state && value <= s.low)
        set_state(id, 0);
}

//------------------------------------------------------------
// Ciclo
//------------------------------------------------------------

void sensor_init(void)
{
    const uint32_t now = millis();

    for (uint8_t id = 0; id < SENSOR_COUNT; id++)
    {
        const SensorDef &def = SENSOR_TABLE[id];
        SensorState &s = sensors[id];
        s = SensorState();
        s.low = def.default_low;
        s.high = def.default_high;

        pinMode(def.pin, def.pull_up ? INPUT_PULLUP : INPUT);

        if (def.kind == SensorKind::DIGITAL_IN)
        {
            // El estado inicial es la lectura actual: no cuenta como activación.
            s.raw = read_digital(def);
            s.state = s.raw;
            s.raw_since = now;
        }
        else
        {
            const int32_t mv = static_cast<int32_t>(analogReadMilliVolts(def.pin));
            s.ema_mv_x16 = mv << 4;
            s.last_sample = now;
            s.state = scale(def, mv) >= s.high ? 1 : 0;
        }
        s.ready = true;
    }
}

void sensor_update(void)
{
    const uint32_t now = millis();

    for (uint8_t id = 0; id < SENSOR_COUNT; id++)
    {
        const SensorDef &def = SENSOR_TABLE[id];
        SensorState &s = sensors[id];
        if (!s.ready)
            continue;

        if (def.kind == SensorKind::DIGITAL_IN)
        {
            const uint8_t raw = read_digital(def);
            if (raw != s.raw)
            {
                s.raw = raw;
                s.raw_since = now;
            }
            else if (raw != s.state && now - s.raw_since >= def.debounce_ms)
            {
                set_state(id, raw);
            }
        }
        else if (now - s.last_sample >= SENSOR_ANALOG_PERIOD_MS)
        {
            s.last_sample = now;
            const int32_t mv_x16 = static_cast<int32_t>(analogReadMilliVolts(def.pin)) << 4;
            s.ema_mv_x16 += (mv_x16 - s.ema_mv_x16) >> SENSOR_EMA_SHIFT;
            update_analog_state(id);
        }
    }
}

//------------------------------------------------------------
// Consultas y ajustes
//------------------------------------------------------------

uint8_t sensor_count(void)
{
    return SENSOR_COUNT;
}

bool sensor_valid(uint8_t id)
{
    return id < SENSOR_COUNT && sensors[id].ready;
}

bool sensor_is_analog(uint8_t id)
{
    return id < SENSOR_COUNT && SENSOR_TABLE[id].kind == SensorKind::ANALOG_IN;
}

const char *sensor_name(uint8_t id)
{
    return id < SENSOR_COUNT ? SENSOR_TABLE[id].name : "?";
}

const char *sensor_unit(uint8_t id)
{
    return id < SENSOR_COUNT ? SENSOR_TABLE[id].unit : "";
}

int32_t sensor_get_state(uint8_t id)
{
    return sensor_valid(id) ? sensors[id].state : -1;
}

int32_t sensor_get_mv(uint8_t id)
{
    if (!sensor_valid(id) || !sensor_is_analog(id))
        return 0;
    // Redondeo al mV más cercano.
    return (sensors[id].ema_mv_x16 + 8) >> 4;
}

int32_t sensor_get_value(uint8_t id)
{
    if (!sensor_valid(id))
        return -1;
    if (!sensor_is_analog(id))
        return sensors[id].state;
    return scale(SENSOR_TABLE[id], sensor_get_mv(id));
}

int32_t sensor_get_count(uint8_t id)
{
    return sensor_valid(id) ? sensors[id].count : -1;
}

bool sensor_set_count(uint8_t id, int32_t value)
{
    if (!sensor_valid(id) || value < 0 || value > SENSOR_LIMIT)
        return false;
    sensors[id].count = value;
    return true;
}

int32_t sensor_get_low(uint8_t id)
{
    return sensor_valid(id) ? sensors[id].low : 0;
}

int32_t sensor_get_high(uint8_t id)
{
    return sensor_valid(id) ? sensors[id].high : 0;
}

bool sensor_set_low(uint8_t id, int32_t value)
{
    if (!sensor_valid(id) || !sensor_is_analog(id) ||
        value < -SENSOR_LIMIT || value > sensors[id].high)
        return false;
    sensors[id].low = value;
    update_analog_state(id);
    return true;
}

bool sensor_set_high(uint8_t id, int32_t value)
{
    if (!sensor_valid(id) || !sensor_is_analog(id) ||
        value > SENSOR_LIMIT || value < sensors[id].low)
        return false;
    sensors[id].high = value;
    update_analog_state(id);
    return true;
}

bool sensor_set_monitor(uint8_t id, bool enabled)
{
    if (!sensor_valid(id))
        return false;
    sensors[id].monitor = enabled;
    return true;
}

bool sensor_get_monitor(uint8_t id)
{
    return sensor_valid(id) && sensors[id].monitor;
}

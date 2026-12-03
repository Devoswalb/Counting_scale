#include <Arduino.h>
#include "keypad.h"
#include "core/event/event_queue.h"
#include "core/model/key_types.h"
#include "modules/console/console.h"
#include "config/pins.h"

#define LONG_PRESS_MS 800
#define DEBOUNCE_MS 25

static uint32_t press_time = 0;
static uint8_t long_sent = 0;
static uint8_t last_btn = 1;     // estado filtrado anterior (1 = suelto)

static uint8_t raw_btn = 1;      // última lectura cruda
static uint8_t stable_btn = 1;   // estado filtrado actual
static uint32_t raw_change_time = 0;

void keypad_init()
{
    pinMode(PIN_ENC_SW, INPUT_PULLUP);
    raw_btn = stable_btn = last_btn = digitalRead(PIN_ENC_SW);
    raw_change_time = millis();
}

// Antirrebote: el estado filtrado solo cambia cuando la lectura cruda
// permanece igual durante DEBOUNCE_MS.
static uint8_t read_debounced(uint32_t now)
{
    const uint8_t raw = digitalRead(PIN_ENC_SW);

    if (raw != raw_btn)
    {
        raw_btn = raw;
        raw_change_time = now;
    }
    else if (raw != stable_btn && (now - raw_change_time) >= DEBOUNCE_MS)
    {
        stable_btn = raw;
    }

    return stable_btn;
}

void keypad_tick()
{
    Event ev = {};
    ev.type = EVT_KEY_PRESS;
    ev.domain = DOMAIN_MENU;

    bool send = false;
    uint32_t now = millis();
    uint8_t btn = read_debounced(now);

    if (btn == 0 && last_btn == 1)
    {
        Console_Print(MSG_DBG,"btn down");
        press_time = now;
        long_sent = 0;
    }

    // Detectar MANTENIDO (long press)
    if (btn == 0 && !long_sent)
    {
        if ((now - press_time) > LONG_PRESS_MS)
        {
            Console_Print(MSG_DBG,"btn loong press");
            ev.value = KEY_LONG;
            send = true;

            long_sent = 1; // evitar repetición
        }
    }

    // Detectar LIBERACIÓN (short press)
    if (btn == 1 && last_btn == 0)
    {
        if (!long_sent)
        {
            Console_Print(MSG_DBG,"btn soltar");
            ev.value = KEY_OK;
            send = true;
        }
    }

    last_btn = btn;
    
    if (send)
    {
        eventQueue_push(ev);
    }
}
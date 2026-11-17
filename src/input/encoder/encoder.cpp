#include <Arduino.h>
#include <RotaryEncoder.h>
#include "encoder.h"
#include "core/event/event_queue.h"
#include "core/model/key_types.h"
#include "modules/console/console.h"
#include "config/pins.h"

static long lastPos = 0;

static RotaryEncoder encoder(
    PIN_ENC_A,
    PIN_ENC_B,
    RotaryEncoder::LatchMode::TWO03);

void encoder_init(void)
{
    encoder.setPosition(0);
}

void encoder_update(void)
{
    Event ev = {};
    ev.type = EVT_KEY_PRESS;
    ev.domain = DOMAIN_MENU;

    bool send = false;

    encoder.tick();
    long pos = encoder.getPosition();

    if (pos != lastPos)
    {
        ev.value = pos > lastPos ? KEY_DOWN : KEY_UP;
        send = true; 
        lastPos = pos;
    }


    // ---------------- ENVÍO EVENTO ----------------
    if (send)
    {
        eventQueue_push(ev);
    }
}

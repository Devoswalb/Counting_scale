#include "event_types.h"

const char* const EventType_str[] =
{
    "EVT_UNKNOW",
    //Eventos externos
    "EVT_SET",
    "EVT_GET",
    "EVT_START",
    "EVT_STOP",
    "EVT_ERROR",
    "EVT_RESET",
    "EVT_SAVE",
    "EVT_HELP",
    "EVT_FACTORY",
    "EVT_KEY_PRESS",
    //Eventos de error
    "EV_PARSE_UNKNOWN",
    "EV_PARSE_INVALID_PARAM",
    // Eventos internos (desde fsm_update)
    "EV_TIMEOUT",
    "EV_HW_FAULT",
    "EV_OPERATION_DONE",
    

};

static_assert(sizeof(EventType_str) / sizeof(EventType_str[0]) == EVT_COUNT,
              "EventType_str debe tener un texto por cada EventType");

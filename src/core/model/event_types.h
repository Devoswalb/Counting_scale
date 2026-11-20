#pragma once
#include <stdint.h>
#include "core/model/domain_types.h"
#include "core/model/param_types.h"
//#include "core/model/command_types.h"
#include "lib/utils/interpreter.h"

typedef enum
{
    //Eventos externos
    EVT_UNKNOW = 0,
    EVT_SET,
    EVT_GET,
    EVT_START,
    EVT_STOP,
    EVT_ERROR,
    EVT_RESET,
    EVT_SAVE,
    EVT_HELP,      // ayuda del lenguaje de comandos (no cambia nada)
    EVT_FACTORY,   // restablecimiento de fábrica (con confirmación)
    EVT_KEY_PRESS,
    //Eventos de error
    EV_PARSE_UNKNOWN,
    EV_PARSE_INVALID_PARAM,
    // Eventos internos (desde fsm_update)
    EV_TIMEOUT,
    EV_HW_FAULT,
    EV_OPERATION_DONE,
    
    EVT_COUNT

} EventType;

extern const char* const EventType_str[];


typedef struct
{
    EventType type;    // Qué ocurrió
    DomainType domain; // MOTOR, LED, SENSOR
    uint8_t id;        // Instancia Quién lo generó / a quién aplica
    ParamType param;   // SPEED, POSITION, ...
    int32_t value;     // Dato asociado
    char val_string[21]; // texto de hasta 20 caracteres (una línea de la LCD)
} Event;

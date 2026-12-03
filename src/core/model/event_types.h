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


// Texto de un comando: hasta 40 caracteres (un paso de receta entre comillas).
#define EVENT_TEXT_LEN 41

// Quién generó el evento: decide si se responde "OK" por consola (serie) o
// se avisa en la LCD (interfaz). 0 = interno, el valor de un Event vacío.
typedef enum
{
    EVT_SRC_INTERNAL = 0,
    EVT_SRC_SERIAL,     // línea de comandos
    EVT_SRC_UI,         // menú (encoder / teclado)
    EVT_SRC_RECIPE,     // paso de una receta en marcha
    EVT_SRC_NET         // consola por red (telnet)
} EventSource;

typedef struct
{
    EventType type;    // Qué ocurrió
    DomainType domain; // SENSOR, OUT, CLOCK...
    uint8_t id;        // Instancia Quién lo generó / a quién aplica
    ParamType param;   // SPEED, POSITION, ...
    int32_t value;     // Dato asociado
    char val_string[EVENT_TEXT_LEN]; // texto (hasta 40 caracteres)
    EventSource source;
} Event;

#pragma once
#include <stdint.h>

typedef enum
{
    PARAM_UNKNOW = 0,
    PARAM_STATE,
    PARAM_SPEED,
    PARAM_DUTY,
    PARAM_TIME,
    // Campos del reloj (dominio CLOCK)
    PARAM_YEAR,
    PARAM_MONTH,
    PARAM_DAY,
    PARAM_HOUR,
    PARAM_MINUTE,
    PARAM_SECOND,
    PARAM_PULSE,     // duración de un pulso en ms (actuadores)
    // Sensores
    PARAM_VALUE,     // valor medido (analógico escalado o estado digital)
    PARAM_COUNTER,   // contador de activaciones (palabra COUNT)
    PARAM_LOW,       // umbral inferior (histéresis)
    PARAM_HIGH,      // umbral superior
    PARAM_COUNT
} ParamType;
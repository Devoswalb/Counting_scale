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
    // Motores
    PARAM_ACCEL,     // aceleración en pasos/s²
    PARAM_POS,       // posición absoluta (destino al escribir)
    PARAM_MOVE,      // movimiento relativo en pasos
    PARAM_RUN,       // giro continuo: +1 / -1, 0 para parar
    PARAM_HOME,      // homing: dirección del final de carrera (+1 / -1)
    PARAM_ORIGIN,    // fija la posición actual sin moverse
    // Consola
    PARAM_LEVEL,     // nivel de mensajes (0..3)
    // Pantalla inicial (textos)
    PARAM_LINE1,
    PARAM_LINE2,
    PARAM_COUNT
} ParamType;
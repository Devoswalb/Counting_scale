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
    // Recetas
    PARAM_ADD,       // añadir un paso al final (texto)
    PARAM_STEP,      // sustituir el paso n (n + texto) / paso en curso
    PARAM_INSERT,    // insertar antes del paso n (n + texto)
    PARAM_DELETE,    // borrar el paso n (0 = todos)
    PARAM_CYCLES,    // ciclos por ejecución (0 = sin fin)
    // WiFi
    PARAM_SSID,      // nombre de la red (texto)
    PARAM_PASS,      // clave de la red (texto)
    // Contadores
    PARAM_INPUT,     // entrada asignada (sensor, -1 = ninguna)
    // Balanza y muestreo
    PARAM_TARGET,    // cantidad objetivo del paquete
    PARAM_TARE,      // tara (SET ... TARE 1)
    PARAM_RSHORT,    // riesgo_corto, ppm
    PARAM_ROVER,     // riesgo_regalo, ppm
    PARAM_BAGSD,     // variación del peso de las bolsas, centésimas de gramo
    PARAM_ACCEPT,    // respuesta a la pregunta del muestreo: 1 contar, 0 descartar
    PARAM_DOUBLE,    // muestreo: límite de la pieza doble, % de la mediana
    PARAM_CAL,       // calibrar la balanza con una masa conocida, en gramos
    PARAM_FACTOR,    // factor de la balanza, cuentas por kg
    PARAM_RAW,       // lectura en bruto del ADC (cuentas)
    PARAM_VERIFY,    // conteo: verificar 1 de cada N paquetes
    PARAM_VBOOST,    // conteo: tras un fallo, verificar 1 de cada N
    PARAM_VSPAN,     // conteo: paquetes con verificación reforzada
    PARAM_KREAL,     // conteo: piezas contadas a mano (respuesta a la verificación)
    PARAM_PIECES,    // granel: piezas de la muestra en bloque
    PARAM_CV,        // granel: CV supuesto de las piezas, en décimas de %
    PARAM_NOISE,     // granel: ruido de la balanza, en mg
    PARAM_SCAN,      // WiFi: buscar las redes disponibles
    PARAM_LOT,       // conteo: número de lote al cerrar la sesión (-1 = no guardar)
    PARAM_COUNT
} ParamType;

// Las máscaras de parámetros son de 64 bits (core/model/bitmask.h).
static_assert(PARAM_COUNT < 64, "Demasiados parámetros para BIT64");
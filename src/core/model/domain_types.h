#pragma once
#include <stdint.h>

typedef enum
{
    DOMAIN_UNKNOW = 0,
    DOMAIN_MOTOR,
    DOMAIN_SENSOR,
    DOMAIN_CUSTOM,
    DOMAIN_MENU,
    DOMAIN_SYSTEM,   // comandos globales (START, STOP, RESET, estado)
    DOMAIN_CLOCK,    // reloj de tiempo real
    DOMAIN_OUTPUT,   // actuadores (OUT <id>)
    DOMAIN_CONSOLE,  // nivel de mensajes de la consola
    DOMAIN_SPLASH,   // pantalla inicial de la LCD
    DOMAIN_RECIPE,   // secuencias de pasos programables
    DOMAIN_WIFI,     // red WiFi y dashboard web
    DOMAIN_COUNTER,  // contadores asignables a una entrada
    DOMAIN_COUNT
} DomainType;
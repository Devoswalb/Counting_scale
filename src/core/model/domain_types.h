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
    DOMAIN_SCALE,    // balanza: peso, tara (y simulador)
    DOMAIN_SAMPLE,   // muestreo pieza a pieza y conteo por peso
    DOMAIN_LOG,      // registro de campo (tablas descargables en CSV)
    DOMAIN_PACK,     // conteo de paquetes
    DOMAIN_BULK,     // conteo a granel (piezas pequeñas)
    DOMAIN_POWER,    // apagado del equipo y apagado automático
    DOMAIN_COUNT
} DomainType;
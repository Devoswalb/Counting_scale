#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "lib/datetime/datetime.h"

// Reloj de la máquina (hora local, sin zona horaria).
//
// Fuente de verdad: el RTC con batería. Al arrancar se copia al reloj del
// sistema del ESP32 y se resincroniza cada hora; las lecturas no usan I2C.
// Sin RTC, la hora puede ajustarse a mano pero se pierde al reiniciar.

typedef enum
{
    CLOCK_SOURCE_NONE = 0, // hora no ajustada
    CLOCK_SOURCE_RTC,      // sincronizada desde el RTC
    CLOCK_SOURCE_MANUAL    // ajustada a mano sin RTC disponible (volátil)
} ClockSource;

void clock_init(void);   // requiere i2c_bus_init()
void clock_update(void); // resincronización periódica con el RTC

bool clock_is_set(void);
bool clock_rtc_present(void);
ClockSource clock_source(void);
const char *clock_source_name(ClockSource source);

// Devuelve false si la hora no está ajustada.
bool clock_now(DateTime *out);
uint32_t clock_epoch(void); // 0 si no está ajustada

// Ajusta la hora: escribe en el RTC (si existe) y en el reloj del sistema.
bool clock_set(const DateTime *dt);

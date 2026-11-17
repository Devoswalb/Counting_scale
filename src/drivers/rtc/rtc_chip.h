#pragma once

#include <stdbool.h>
#include "lib/datetime/datetime.h"

// Driver mínimo para RTC DS3231 (hardware) y DS1307 (simulación en Wokwi).
// Ambos usan la dirección I2C 0x68 y el mismo formato en los registros 0x00..0x06.
// Requiere i2c_bus_init().

#define RTC_I2C_ADDRESS 0x68

bool rtc_chip_present(void);

// Lee la fecha y hora. Devuelve false si el chip no responde o si los
// registros no contienen una fecha válida. `halted` = oscilador parado (DS1307).
bool rtc_chip_read(DateTime *out, bool *halted);

// Escribe la fecha y hora (y arranca el oscilador del DS1307).
bool rtc_chip_write(const DateTime *dt);

#pragma once

// Bus I2C compartido (LCD, RTC y futuros expansores). Llamar una vez,
// antes de inicializar cualquier dispositivo I2C.
void i2c_bus_init(void);

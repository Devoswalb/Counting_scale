#include "i2c_bus.h"

#include <Wire.h>
#include "config/pins.h"

void i2c_bus_init(void)
{
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
}

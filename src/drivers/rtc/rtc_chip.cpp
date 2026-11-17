#include "rtc_chip.h"

#include <Wire.h>

bool rtc_chip_present(void)
{
    Wire.beginTransmission(RTC_I2C_ADDRESS);
    return Wire.endTransmission() == 0;
}

bool rtc_chip_read(DateTime *out, bool *halted)
{
    Wire.beginTransmission(RTC_I2C_ADDRESS);
    Wire.write(static_cast<uint8_t>(0x00));
    if (Wire.endTransmission(false) != 0)
        return false;

    if (Wire.requestFrom(static_cast<uint8_t>(RTC_I2C_ADDRESS),
                         static_cast<uint8_t>(DATETIME_RTC_REG_COUNT)) != DATETIME_RTC_REG_COUNT)
        return false;

    uint8_t regs[DATETIME_RTC_REG_COUNT];
    for (uint8_t i = 0; i < DATETIME_RTC_REG_COUNT; i++)
        regs[i] = static_cast<uint8_t>(Wire.read());

    return datetime_from_rtc_regs(regs, out, halted);
}

bool rtc_chip_write(const DateTime *dt)
{
    if (!datetime_is_valid(dt))
        return false;

    uint8_t regs[DATETIME_RTC_REG_COUNT];
    datetime_to_rtc_regs(dt, regs);

    Wire.beginTransmission(RTC_I2C_ADDRESS);
    Wire.write(static_cast<uint8_t>(0x00));
    Wire.write(regs, DATETIME_RTC_REG_COUNT);
    return Wire.endTransmission() == 0;
}

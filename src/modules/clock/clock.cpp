#include "clock.h"

#include <Arduino.h>
#include <sys/time.h>
#include <time.h>
#include "drivers/rtc/rtc_chip.h"
#include "modules/console/console.h"

#define CLOCK_RESYNC_MS (60UL * 60UL * 1000UL) // cada hora

static bool rtc_present = false;
static ClockSource source = CLOCK_SOURCE_NONE;
static uint32_t last_sync = 0;

static void set_system_time(const DateTime *dt)
{
    struct timeval tv;
    tv.tv_sec = static_cast<time_t>(datetime_to_epoch(dt));
    tv.tv_usec = 0;
    settimeofday(&tv, NULL);
}

// Copia la hora del RTC al reloj del sistema.
static bool sync_from_rtc(bool verbose)
{
    DateTime dt;
    bool halted = false;

    if (!rtc_chip_read(&dt, &halted))
    {
        if (verbose)
            Console_Print(MSG_ERR, "RTC: invalid date, set it with SET CLOCK 0 YYYY-MM-DD");
        return false;
    }

    if (halted)
    {
        if (verbose)
            Console_Print(MSG_ERR, "RTC: oscillator stopped, set the clock");
        return false;
    }

    set_system_time(&dt);
    source = CLOCK_SOURCE_RTC;
    return true;
}

void clock_init(void)
{
    rtc_present = rtc_chip_present();
    last_sync = millis();

    if (!rtc_present)
    {
        Console_Print(MSG_ERR, "RTC not found at 0x%02X", RTC_I2C_ADDRESS);
        return;
    }

    if (sync_from_rtc(true))
    {
        DateTime now;
        char text[DATETIME_TEXT_LEN];
        clock_now(&now);
        datetime_format(&now, text, sizeof(text));
        Console_Print(MSG_LOG, "Clock %s (RTC)", text);
    }
}

void clock_update(void)
{
    if (!rtc_present || millis() - last_sync < CLOCK_RESYNC_MS)
        return;

    last_sync = millis();
    if (!sync_from_rtc(false))
        Console_Print(MSG_ERR, "RTC: resync failed");
}

bool clock_is_set(void)
{
    return source != CLOCK_SOURCE_NONE;
}

bool clock_rtc_present(void)
{
    return rtc_present;
}

ClockSource clock_source(void)
{
    return source;
}

const char *clock_source_name(ClockSource s)
{
    switch (s)
    {
    case CLOCK_SOURCE_RTC:
        return "RTC";
    case CLOCK_SOURCE_MANUAL:
        return "MANUAL";
    default:
        return "NOT SET";
    }
}

uint32_t clock_epoch(void)
{
    if (!clock_is_set())
        return 0;
    return static_cast<uint32_t>(time(NULL));
}

bool clock_now(DateTime *out)
{
    if (!clock_is_set())
        return false;

    datetime_from_epoch(clock_epoch(), out);
    return true;
}

bool clock_set(const DateTime *dt)
{
    if (!datetime_is_valid(dt))
        return false;

    if (rtc_present)
    {
        if (!rtc_chip_write(dt))
        {
            Console_Print(MSG_ERR, "RTC write failed");
            return false;
        }
        source = CLOCK_SOURCE_RTC;
    }
    else
    {
        Console_Print(MSG_ERR, "No RTC: time will be lost on reset");
        source = CLOCK_SOURCE_MANUAL;
    }

    set_system_time(dt);
    last_sync = millis();
    return true;
}

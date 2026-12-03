#include "datetime.h"

#include <stdio.h>

//------------------------------------------------------------
// Calendario
//------------------------------------------------------------

bool datetime_is_leap_year(uint16_t year)
{
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

uint8_t datetime_days_in_month(uint16_t year, uint8_t month)
{
    static const uint8_t DAYS[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if (month < 1 || month > 12)
        return 0;
    if (month == 2 && datetime_is_leap_year(year))
        return 29;
    return DAYS[month - 1];
}

bool datetime_is_valid(const DateTime *dt)
{
    return dt &&
           dt->year >= DATETIME_MIN_YEAR && dt->year <= DATETIME_MAX_YEAR &&
           dt->month >= 1 && dt->month <= 12 &&
           dt->day >= 1 && dt->day <= datetime_days_in_month(dt->year, dt->month) &&
           dt->hour <= 23 && dt->minute <= 59 && dt->second <= 59;
}

// Días desde 1970-01-01 (algoritmo "days from civil" de H. Hinnant).
static int32_t days_from_civil(int32_t y, uint32_t m, uint32_t d)
{
    y -= m <= 2;
    const int32_t era = (y >= 0 ? y : y - 399) / 400;
    const uint32_t yoe = static_cast<uint32_t>(y - era * 400);
    const uint32_t mp = m > 2 ? m - 3 : m + 9; // marzo = 0 ... febrero = 11
    const uint32_t doy = (153 * mp + 2) / 5 + d - 1;
    const uint32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int32_t>(doe) - 719468;
}

uint8_t datetime_weekday(const DateTime *dt)
{
    // 1970-01-01 fue jueves (ISO 4).
    const int32_t days = days_from_civil(dt->year, dt->month, dt->day);
    return static_cast<uint8_t>((days + 3) % 7 + 1);
}

uint32_t datetime_to_epoch(const DateTime *dt)
{
    const int32_t days = days_from_civil(dt->year, dt->month, dt->day);
    return static_cast<uint32_t>(days) * 86400UL +
           dt->hour * 3600UL + dt->minute * 60UL + dt->second;
}

void datetime_from_epoch(uint32_t epoch, DateTime *out)
{
    const uint32_t secs = epoch % 86400UL;
    int32_t z = static_cast<int32_t>(epoch / 86400UL) + 719468;

    // Inverso de days_from_civil.
    const int32_t era = z / 146097;
    const uint32_t doe = static_cast<uint32_t>(z - era * 146097);
    const uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const uint32_t mp = (5 * doy + 2) / 153;
    const uint32_t d = doy - (153 * mp + 2) / 5 + 1;
    const uint32_t m = mp < 10 ? mp + 3 : mp - 9;
    const int32_t y = static_cast<int32_t>(yoe) + era * 400 + (m <= 2);

    out->year = static_cast<uint16_t>(y);
    out->month = static_cast<uint8_t>(m);
    out->day = static_cast<uint8_t>(d);
    out->hour = static_cast<uint8_t>(secs / 3600);
    out->minute = static_cast<uint8_t>((secs % 3600) / 60);
    out->second = static_cast<uint8_t>(secs % 60);
}

//------------------------------------------------------------
// Texto
//------------------------------------------------------------

// Lee exactamente `digits` cifras decimales.
static bool read_number(const char *text, uint8_t digits, uint16_t *out)
{
    uint16_t value = 0;
    for (uint8_t i = 0; i < digits; i++)
    {
        if (text[i] < '0' || text[i] > '9')
            return false;
        value = static_cast<uint16_t>(value * 10 + (text[i] - '0'));
    }
    *out = value;
    return true;
}

bool datetime_parse_date(const char *text, DateTime *dt)
{
    uint16_t y, m, d;
    if (!text || !dt ||
        !read_number(text, 4, &y) || text[4] != '-' ||
        !read_number(text + 5, 2, &m) || text[7] != '-' ||
        !read_number(text + 8, 2, &d) || text[10] != '\0')
        return false;

    DateTime candidate = *dt;
    candidate.year = y;
    candidate.month = static_cast<uint8_t>(m);
    candidate.day = static_cast<uint8_t>(d);
    if (!datetime_is_valid(&candidate))
        return false;

    *dt = candidate;
    return true;
}

bool datetime_parse_time(const char *text, DateTime *dt)
{
    uint16_t h, mi, s = 0;
    if (!text || !dt ||
        !read_number(text, 2, &h) || text[2] != ':' ||
        !read_number(text + 3, 2, &mi))
        return false;

    if (text[5] == ':')
    {
        if (!read_number(text + 6, 2, &s) || text[8] != '\0')
            return false;
    }
    else if (text[5] != '\0')
    {
        return false;
    }

    if (h > 23 || mi > 59 || s > 59)
        return false;

    dt->hour = static_cast<uint8_t>(h);
    dt->minute = static_cast<uint8_t>(mi);
    dt->second = static_cast<uint8_t>(s);
    return true;
}

bool datetime_parse_datetime(const char *text, DateTime *dt)
{
    // "YYYY-MM-DD" + ' ' + "HH:MM[:SS]"
    if (!text || !dt || text[0] == '\0')
        return false;

    char date[11];
    for (uint8_t i = 0; i < 10; i++)
    {
        if (text[i] == '\0')
            return false;
        date[i] = text[i];
    }
    date[10] = '\0';
    if (text[10] != ' ')
        return false;

    DateTime candidate = *dt;
    if (!datetime_parse_date(date, &candidate) ||
        !datetime_parse_time(text + 11, &candidate))
        return false;

    *dt = candidate;
    return true;
}

bool datetime_set_field(DateTime *dt, DateTimeField field, int32_t value)
{
    if (!dt)
        return false;

    DateTime c = *dt;
    switch (field)
    {
    case DT_FIELD_YEAR:
        if (value < DATETIME_MIN_YEAR || value > DATETIME_MAX_YEAR)
            return false;
        c.year = static_cast<uint16_t>(value);
        break;
    case DT_FIELD_MONTH:
        if (value < 1 || value > 12)
            return false;
        c.month = static_cast<uint8_t>(value);
        break;
    case DT_FIELD_DAY:
        if (value < 1 || value > datetime_days_in_month(c.year, c.month))
            return false;
        c.day = static_cast<uint8_t>(value);
        break;
    case DT_FIELD_HOUR:
        if (value < 0 || value > 23)
            return false;
        c.hour = static_cast<uint8_t>(value);
        break;
    case DT_FIELD_MINUTE:
        if (value < 0 || value > 59)
            return false;
        c.minute = static_cast<uint8_t>(value);
        break;
    case DT_FIELD_SECOND:
        if (value < 0 || value > 59)
            return false;
        c.second = static_cast<uint8_t>(value);
        break;
    default:
        return false;
    }

    // Recortar el día al cambiar de año o mes.
    const uint8_t last = datetime_days_in_month(c.year, c.month);
    if (c.day > last)
        c.day = last;

    if (!datetime_is_valid(&c))
        return false;

    *dt = c;
    return true;
}

int32_t datetime_get_field(const DateTime *dt, DateTimeField field)
{
    switch (field)
    {
    case DT_FIELD_YEAR:
        return dt->year;
    case DT_FIELD_MONTH:
        return dt->month;
    case DT_FIELD_DAY:
        return dt->day;
    case DT_FIELD_HOUR:
        return dt->hour;
    case DT_FIELD_MINUTE:
        return dt->minute;
    case DT_FIELD_SECOND:
        return dt->second;
    default:
        return -1;
    }
}

void datetime_format(const DateTime *dt, char *out, size_t size)
{
    snprintf(out, size, "%04u-%02u-%02u %02u:%02u:%02u",
             static_cast<unsigned>(dt->year), static_cast<unsigned>(dt->month),
             static_cast<unsigned>(dt->day), static_cast<unsigned>(dt->hour),
             static_cast<unsigned>(dt->minute), static_cast<unsigned>(dt->second));
}

//------------------------------------------------------------
// Registros RTC (BCD)
//------------------------------------------------------------

static bool bcd_to_bin(uint8_t bcd, uint8_t *out)
{
    const uint8_t hi = bcd >> 4;
    const uint8_t lo = bcd & 0x0F;
    if (hi > 9 || lo > 9)
        return false;
    *out = static_cast<uint8_t>(hi * 10 + lo);
    return true;
}

static uint8_t bin_to_bcd(uint8_t value)
{
    return static_cast<uint8_t>(((value / 10) << 4) | (value % 10));
}

bool datetime_from_rtc_regs(const uint8_t regs[DATETIME_RTC_REG_COUNT],
                            DateTime *out, bool *halted)
{
    uint8_t sec, min, hour, day, month, year;

    if (halted)
        *halted = (regs[0] & 0x80) != 0;

    if (!bcd_to_bin(regs[0] & 0x7F, &sec) ||
        !bcd_to_bin(regs[1] & 0x7F, &min) ||
        !bcd_to_bin(regs[4] & 0x3F, &day) ||
        !bcd_to_bin(regs[5] & 0x1F, &month) ||
        !bcd_to_bin(regs[6], &year))
        return false;

    if (regs[2] & 0x40)
    {
        // Modo 12 h: bit 5 = PM, bits 4..0 = hora 1..12.
        uint8_t h12;
        if (!bcd_to_bin(regs[2] & 0x1F, &h12) || h12 < 1 || h12 > 12)
            return false;
        hour = static_cast<uint8_t>(h12 % 12 + ((regs[2] & 0x20) ? 12 : 0));
    }
    else if (!bcd_to_bin(regs[2] & 0x3F, &hour))
    {
        return false;
    }

    DateTime dt;
    dt.year = static_cast<uint16_t>(DATETIME_MIN_YEAR + year);
    dt.month = month;
    dt.day = day;
    dt.hour = hour;
    dt.minute = min;
    dt.second = sec;
    if (!datetime_is_valid(&dt))
        return false;

    *out = dt;
    return true;
}

void datetime_to_rtc_regs(const DateTime *dt, uint8_t regs[DATETIME_RTC_REG_COUNT])
{
    regs[0] = bin_to_bcd(dt->second);   // bit 7 = 0: oscilador en marcha (DS1307)
    regs[1] = bin_to_bcd(dt->minute);
    regs[2] = bin_to_bcd(dt->hour);     // bit 6 = 0: modo 24 h
    regs[3] = datetime_weekday(dt);     // 1..7
    regs[4] = bin_to_bcd(dt->day);
    regs[5] = bin_to_bcd(dt->month);
    regs[6] = bin_to_bcd(static_cast<uint8_t>(dt->year - DATETIME_MIN_YEAR));
}

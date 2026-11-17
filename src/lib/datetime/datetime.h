#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

// Fecha y hora local, sin zona horaria. Rango soportado: 2000-01-01 .. 2099-12-31
// (el rango que almacenan los RTC DS1307/DS3231).

#define DATETIME_MIN_YEAR 2000
#define DATETIME_MAX_YEAR 2099

// "YYYY-MM-DD HH:MM:SS" + terminador
#define DATETIME_TEXT_LEN 20

typedef struct
{
    uint16_t year;  // 2000..2099
    uint8_t month;  // 1..12
    uint8_t day;    // 1..31
    uint8_t hour;   // 0..23
    uint8_t minute; // 0..59
    uint8_t second; // 0..59
} DateTime;

bool datetime_is_leap_year(uint16_t year);
uint8_t datetime_days_in_month(uint16_t year, uint8_t month);
bool datetime_is_valid(const DateTime *dt);

// Día de la semana ISO: 1 = lunes ... 7 = domingo.
uint8_t datetime_weekday(const DateTime *dt);

// Segundos desde 1970-01-01 00:00:00 (sin zona horaria).
uint32_t datetime_to_epoch(const DateTime *dt);
void datetime_from_epoch(uint32_t epoch, DateTime *out);

// Lectura de texto. Solo modifican `dt` si el texto es válido.
//   datetime_parse_date: "YYYY-MM-DD" (cambia año, mes y día)
//   datetime_parse_time: "HH:MM:SS" o "HH:MM" (cambia hora, minuto y segundo)
bool datetime_parse_date(const char *text, DateTime *dt);
bool datetime_parse_time(const char *text, DateTime *dt);

// "YYYY-MM-DD HH:MM" o "YYYY-MM-DD HH:MM:SS" (fecha y hora a la vez).
bool datetime_parse_datetime(const char *text, DateTime *dt);

typedef enum
{
    DT_FIELD_YEAR = 0,
    DT_FIELD_MONTH,
    DT_FIELD_DAY,
    DT_FIELD_HOUR,
    DT_FIELD_MINUTE,
    DT_FIELD_SECOND,
    DT_FIELD_COUNT
} DateTimeField;

// Cambia un campo. Al cambiar año o mes, el día se recorta al último día
// del mes si hace falta (31 de enero -> febrero = 28/29). Un día que no
// existe en el mes actual se rechaza. Solo modifica `dt` si tiene éxito.
bool datetime_set_field(DateTime *dt, DateTimeField field, int32_t value);
int32_t datetime_get_field(const DateTime *dt, DateTimeField field);

// "YYYY-MM-DD HH:MM:SS"
void datetime_format(const DateTime *dt, char *out, size_t size);

// Registros 0x00..0x06 de DS1307/DS3231 (BCD, modo 24 h).
#define DATETIME_RTC_REG_COUNT 7

// Devuelve false si los registros no forman una fecha válida.
// `halted` indica el bit CH del DS1307 (oscilador parado); siempre 0 en DS3231.
bool datetime_from_rtc_regs(const uint8_t regs[DATETIME_RTC_REG_COUNT],
                            DateTime *out, bool *halted);
void datetime_to_rtc_regs(const DateTime *dt, uint8_t regs[DATETIME_RTC_REG_COUNT]);

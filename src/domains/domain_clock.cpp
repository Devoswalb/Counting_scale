#include "domain_clock.h"

#include <string.h>
#include "lib/datetime/datetime.h"
#include "modules/clock/clock.h"
#include "modules/console/console.h"

// Correspondencia ParamType -> campo de DateTime. Devuelve false si no es un campo.
static bool param_to_field(ParamType param, DateTimeField *out)
{
    switch (param)
    {
    case PARAM_YEAR:
        *out = DT_FIELD_YEAR;
        return true;
    case PARAM_MONTH:
        *out = DT_FIELD_MONTH;
        return true;
    case PARAM_DAY:
        *out = DT_FIELD_DAY;
        return true;
    case PARAM_HOUR:
        *out = DT_FIELD_HOUR;
        return true;
    case PARAM_MINUTE:
        *out = DT_FIELD_MINUTE;
        return true;
    case PARAM_SECOND:
        *out = DT_FIELD_SECOND;
        return true;
    default:
        return false;
    }
}

// Hora actual, o 2000-01-01 00:00:00 si el reloj no está ajustado.
static DateTime current_or_base(void)
{
    DateTime dt = {DATETIME_MIN_YEAR, 1, 1, 0, 0, 0};
    clock_now(&dt);
    return dt;
}

static void clock_print(void)
{
    DateTime now;
    if (!clock_now(&now))
    {
        Console_Print(MSG_NONE, "CLOCK NOT SET (RTC %s)",
                      clock_rtc_present() ? "present" : "missing");
        return;
    }

    char text[DATETIME_TEXT_LEN];
    datetime_format(&now, text, sizeof(text));
    Console_Print(MSG_NONE, "CLOCK %s (%s)", text, clock_source_name(clock_source()));
}

static void apply(const DateTime *dt)
{
    if (clock_set(dt))
        clock_print();
}

static void clock_set_text(const char *text)
{
    DateTime dt = current_or_base();

    bool parsed;
    if (strchr(text, ' '))
        parsed = datetime_parse_datetime(text, &dt);
    else if (strchr(text, '-'))
        parsed = datetime_parse_date(text, &dt);
    else if (strchr(text, ':'))
        parsed = datetime_parse_time(text, &dt);
    else
        parsed = false;

    if (!parsed)
    {
        Console_Print(MSG_ERR, "Usage: SET CLOCK 0 YYYY-MM-DD | HH:MM[:SS] | \"YYYY-MM-DD HH:MM\"");
        return;
    }

    apply(&dt);
}

static void clock_set_field(ParamType param, int32_t value)
{
    DateTimeField field;
    DateTime dt = current_or_base();

    if (!param_to_field(param, &field) || !datetime_set_field(&dt, field, value))
    {
        Console_Print(MSG_ERR, "CLOCK: invalid value %ld", static_cast<long>(value));
        return;
    }

    apply(&dt);
}

void machine_clock_handle(const Event &evt)
{
    switch (evt.type)
    {
    case EVT_GET:
        // GET con campo lo responde el núcleo mediante clock_get; aquí llega
        // GET sin campo, o con campo si el reloj no está ajustado.
        clock_print();
        break;

    case EVT_SET:
        if (evt.param == PARAM_UNKNOW)
            clock_set_text(evt.val_string);
        else
            clock_set_field(evt.param, evt.value);
        break;

    default:
        Console_Print(MSG_ERR, "CLOCK: command not supported");
        break;
    }
}

static bool clock_get(uint8_t id, ParamType param, int32_t *out)
{
    (void)id;
    DateTimeField field;
    DateTime now;

    if (!param_to_field(param, &field) || !clock_now(&now))
        return false;

    *out = datetime_get_field(&now, field);
    return true;
}

static const DomainOps CLOCK_OPS = {machine_clock_handle, clock_get, NULL};

const DomainOps *domain_clock_ops(void)
{
    return &CLOCK_OPS;
}

#include "domain_clock.h"

#include <string.h>
#include "lib/datetime/datetime.h"
#include "modules/clock/clock.h"
#include "modules/console/console.h"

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

static void clock_set_text(const char *text)
{
    // Partir de la hora actual; si no está ajustada, de 2000-01-01 00:00:00.
    DateTime dt = {DATETIME_MIN_YEAR, 1, 1, 0, 0, 0};
    clock_now(&dt);

    bool parsed;
    if (strchr(text, '-'))
        parsed = datetime_parse_date(text, &dt);
    else if (strchr(text, ':'))
        parsed = datetime_parse_time(text, &dt);
    else
        parsed = false;

    if (!parsed)
    {
        Console_Print(MSG_ERR, "Usage: SET CLOCK 0 YYYY-MM-DD | HH:MM[:SS]");
        return;
    }

    if (clock_set(&dt))
        clock_print();
}

void machine_clock_handle(const Event &evt)
{
    switch (evt.type)
    {
    case EVT_GET:
        clock_print();
        break;

    case EVT_SET:
        clock_set_text(evt.val_string);
        break;

    default:
        Console_Print(MSG_ERR, "CLOCK: command not supported");
        break;
    }
}

static const DomainOps CLOCK_OPS = {machine_clock_handle, NULL, NULL};

const DomainOps *domain_clock_ops(void)
{
    return &CLOCK_OPS;
}

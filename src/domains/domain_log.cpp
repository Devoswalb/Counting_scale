#include "domain_log.h"

#include "lib/field_log/csv.h"
#include "modules/console/console.h"
#include "modules/field_log/field_log.h"

static flog::Table table_of(uint8_t id)
{
    return static_cast<flog::Table>(id);
}

static int32_t used_pct(const flog::RotatingLog &log)
{
    return static_cast<int32_t>(log.count() * 100u / log.capacity());
}

static void print_log(uint8_t id)
{
    flog::FieldRecorder *rec = field_log_recorder();
    if (!rec)
    {
        Console_Print(MSG_ERR, "LOG: field log not available");
        return;
    }
    const flog::RotatingLog &log = rec->log(table_of(id));
    Console_Print(MSG_OUT, "LOG %u %s %lu/%lu rows (%ld%%)%s", static_cast<unsigned>(id),
                  flog::csv_file_name(table_of(id)), static_cast<unsigned long>(log.count()),
                  static_cast<unsigned long>(log.capacity()), static_cast<long>(used_pct(log)),
                  log.near_loss() ? " NEAR_FULL: download it" : "");
}

void machine_log_handle(const Event &evt)
{
    if (evt.id > 2)
        return;
    switch (evt.type)
    {
    case EVT_GET:
        print_log(evt.id);
        break;
    case EVT_SET:
    {
        flog::FieldRecorder *rec = field_log_recorder();
        if (evt.param != PARAM_DELETE || evt.value != 1)
        {
            Console_Print(MSG_ERR, "Usage: SET LOG <id> DELETE 1 | COUNT, VALUE and STATE are read-only");
            break;
        }
        if (!rec || !rec->clear(table_of(evt.id)))
        {
            Console_Print(MSG_ERR, "LOG: could not delete");
            break;
        }
        Console_Print(MSG_OUT, "LOG %u deleted", static_cast<unsigned>(evt.id));
        break;
    }
    default:
        Console_Print(MSG_ERR, "LOG: command not supported");
        break;
    }
}

static bool log_get(uint8_t id, ParamType param, int32_t *out)
{
    flog::FieldRecorder *rec = field_log_recorder();
    if (id > 2 || !rec)
        return false;
    const flog::RotatingLog &log = rec->log(table_of(id));
    switch (param)
    {
    case PARAM_COUNTER:
        *out = static_cast<int32_t>(log.count());
        return true;
    case PARAM_VALUE:
        *out = used_pct(log);
        return true;
    case PARAM_STATE:
        *out = log.near_loss() ? 1 : 0;
        return true;
    default:
        return false;
    }
}

static const DomainOps LOG_OPS = {machine_log_handle, log_get, nullptr};

const DomainOps *domain_log_ops(void)
{
    return &LOG_OPS;
}

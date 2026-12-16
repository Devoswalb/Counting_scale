#include "field_log.h"

#include <Arduino.h>
#include <LittleFS.h>

#include "config/machine_config.h"
#include "modules/clock/clock.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"
#include "modules/scale/scale.h"
#include "modules/system/system.h"

namespace
{
class LittleLogFs : public flog::LogFs
{
public:
    bool append(const char *path, const void *data, size_t len) override
    {
        File f = LittleFS.open(path, FILE_APPEND);
        if (!f)
            return false;
        const size_t n = f.write(static_cast<const uint8_t *>(data), len);
        f.close();
        return n == len;
    }

    long size(const char *path) override
    {
        if (!LittleFS.exists(path))
            return -1;
        File f = LittleFS.open(path, FILE_READ);
        if (!f)
            return -1;
        const long s = static_cast<long>(f.size());
        f.close();
        return s;
    }

    bool read(const char *path, size_t offset, void *buf, size_t len) override
    {
        File f = LittleFS.open(path, FILE_READ);
        if (!f)
            return false;
        const bool ok = f.seek(offset) && f.read(static_cast<uint8_t *>(buf), len) == len;
        f.close();
        return ok;
    }

    bool remove(const char *path) override
    {
        return !LittleFS.exists(path) || LittleFS.remove(path);
    }

    bool rename(const char *from, const char *to) override
    {
        return LittleFS.rename(from, to);
    }
};

LittleLogFs fs;
flog::FieldRecorder recorder(&fs);
bool ready = false;

void write_failed(void)
{
    Console_Print(MSG_ERR, "LOG: write failed (flash full or damaged?)");
}

void warn_near_loss(flog::Table table)
{
    if (recorder.log(table).near_loss())
        Console_Print(MSG_ERR, "LOG: %s nearly full, download it: the oldest rows will be overwritten",
                      table == flog::Table::SESSIONS ? "sessions"
                      : table == flog::Table::PIECES ? "pieces"
                      : table == flog::Table::LOTS   ? "lots"
                                                     : "packages");
}
} // namespace

bool field_log_init(void)
{
    // true: si la partición no tiene un LittleFS válido, se formatea.
    ready = LittleFS.begin(true);
    if (!ready)
    {
        Console_Print(MSG_ERR, "LOG: LittleFS not available, field log disabled");
        return false;
    }
    recorder.init();
    return true;
}

bool field_log_ready(void)
{
    return ready;
}

void field_log_session_begin(void)
{
    if (!ready)
        return;
    const uint16_t id = recorder.begin(millis(), clock_epoch());
    Console_Print(MSG_LOG, "LOG: session %u", static_cast<unsigned>(id));
    warn_near_loss(flog::Table::PIECES);
}

void field_log_session_end(const weigh::SamplingSession &s, bool abandoned)
{
    if (!ready || !recorder.is_open())
        return;
    flog::SessionContext ctx;
    ctx.fw = FIRMWARE_VERSION;
    ctx.cal_id = machine_config_get()->scale.cal_id;
    const float rate = scale_rate();
    ctx.adc_rate = rate > 255.0f ? 255 : static_cast<uint8_t>(rate + 0.5f);
    if (!recorder.end(s, millis(), clock_epoch(), ctx, abandoned))
        write_failed();
    warn_near_loss(flog::Table::SESSIONS);
}

bool field_log_session_open(void)
{
    return ready && recorder.is_open();
}

uint16_t field_log_session_id(void)
{
    return recorder.session_id();
}

void field_log_event(weigh::SampleEvent event, float weight_g)
{
    flog::PieceState state;
    if (!ready || !flog::piece_state_for(event, &state))
        return;
    if (!recorder.piece(state, weight_g, scale_last_settle_ms(), millis()))
        write_failed();
}

void field_log_resolved(weigh::SampleEvent kind, weigh::Decision decision, float weight_g, uint16_t settle_ms)
{
    if (!ready)
        return;
    if (!recorder.piece(flog::piece_state_resolved(kind, decision), weight_g, settle_ms, millis()))
        write_failed();
}

void field_log_package(const weigh::Weighing &w)
{
    if (!ready)
        return;
    if (!recorder.package(w, clock_epoch()))
        write_failed();
    else if (w.attempt == 1 && recorder.log(flog::Table::PACKAGES).near_loss() &&
             w.package % 50 == 1) // no avisar en cada paquete
        warn_near_loss(flog::Table::PACKAGES);
}

bool field_log_lot(const flog::LotSummary &s)
{
    if (!ready)
        return false;
    if (!recorder.lot(s))
    {
        write_failed();
        return false;
    }
    warn_near_loss(flog::Table::LOTS);
    return true;
}

uint16_t field_log_last_lot(void)
{
    return ready ? recorder.last_lot() : 0;
}

bool field_log_lot_exists(uint16_t lot)
{
    return ready && recorder.lot_exists(lot);
}

flog::FieldRecorder *field_log_recorder(void)
{
    return ready ? &recorder : nullptr;
}

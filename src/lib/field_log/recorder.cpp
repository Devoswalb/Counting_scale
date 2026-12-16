#include "recorder.h"

#include <math.h>
#include <string.h>

namespace flog
{

namespace
{
// Los nombres llevan la versión del formato del registro (records.h).
const char *const META_PATH = "/logmeta";

int32_t to_cg(double grams)
{
    return static_cast<int32_t>(lround(grams * 100.0));
}

uint16_t clamp_u16(double v)
{
    if (!(v > 0.0))
        return 0;
    return v >= 65535.0 ? 65535 : static_cast<uint16_t>(lround(v));
}

uint32_t to_ppm(double p)
{
    return static_cast<uint32_t>(lround(p * 1e6));
}
} // namespace

bool piece_state_for(weigh::SampleEvent event, PieceState *out)
{
    switch (event)
    {
    case weigh::SampleEvent::PIECE_ACCEPTED:
        *out = PieceState::OK;
        return true;
    case weigh::SampleEvent::PIECE_REMOVED:
        *out = PieceState::REMOVED;
        return true;
    case weigh::SampleEvent::REMOVAL_UNMATCHED:
        *out = PieceState::REMOVAL_UNMATCHED;
        return true;
    case weigh::SampleEvent::TRAY_OFF:
        *out = PieceState::TRAY_OFF;
        return true;
    case weigh::SampleEvent::TRAY_EMPTIED:
        *out = PieceState::TRAY_EMPTIED;
        return true;
    case weigh::SampleEvent::FIRST_INCONSISTENT:
        *out = PieceState::INCONSISTENT;
        return true;
    default:
        return false; // NONE, PENDING_DECISION; las preguntas se registran al responderlas
    }
}

PieceState piece_state_resolved(weigh::SampleEvent kind, weigh::Decision decision)
{
    const bool counted = decision == weigh::Decision::ACCEPT;
    if (kind == weigh::SampleEvent::SUSPECT_DOUBLE)
        return counted ? PieceState::DOUBLE_COUNTED : PieceState::DOUBLE_DISCARDED;
    return counted ? PieceState::RANGE_COUNTED : PieceState::RANGE_DISCARDED;
}

FieldRecorder::FieldRecorder(LogFs *fs)
    : fs_(fs), sessions_(fs, "/ses1", sizeof(SessionRecord), SESSION_SEGMENT),
      pieces_(fs, "/pz1", sizeof(PieceRecord), PIECE_SEGMENT),
      packages_(fs, "/pq1", sizeof(PackageRecord), PACKAGE_SEGMENT),
      lots_(fs, "/lot1", sizeof(LotRecord), LOT_SEGMENT)
{
}

void FieldRecorder::init()
{
    uint16_t last = 0;
    if (fs_->size(META_PATH) == static_cast<long>(sizeof(last)))
        fs_->read(META_PATH, 0, &last, sizeof(last));
    SessionRecord s;
    if (sessions_.read_last(&s) && s.session > last)
        last = s.session;
    PieceRecord p;
    if (pieces_.read_last(&p) && p.session > last)
        last = p.session;
    last_session_ = last;
    open_ = false;
}

void FieldRecorder::save_last_session()
{
    fs_->remove(META_PATH);
    fs_->append(META_PATH, &last_session_, sizeof(last_session_));
}

uint16_t FieldRecorder::begin(uint32_t now_ms, uint32_t epoch)
{
    last_session_ = static_cast<uint16_t>(last_session_ + 1);
    if (last_session_ == 0)
        last_session_ = 1;
    save_last_session();
    session_ = last_session_;
    open_ = true;
    start_ms_ = now_ms;
    start_epoch_ = epoch;
    piece_index_ = 0;
    return session_;
}

bool FieldRecorder::piece(PieceState state, float weight_g, uint16_t settle_ms, uint32_t now_ms)
{
    if (!open_)
        return false;
    PieceRecord r;
    memset(&r, 0, sizeof(r));
    r.session = session_;
    r.i = ++piece_index_;
    r.t_ms = now_ms - start_ms_;
    r.weight_cg = to_cg(weight_g);
    r.settle_ms = settle_ms;
    r.state = static_cast<uint8_t>(state);
    return pieces_.append(&r);
}

bool FieldRecorder::end(const weigh::SamplingSession &s, uint32_t now_ms, uint32_t epoch, const SessionContext &ctx,
                        bool abandoned)
{
    if (!open_)
        return false;
    open_ = false;

    const weigh::SessionConfig &cfg = s.config();
    const weigh::SessionMetrics &m = s.metrics();
    SessionRecord r;
    memset(&r, 0, sizeof(r));
    r.session = session_;
    r.start_epoch = start_epoch_;
    r.end_epoch = epoch;
    r.duration_ms = now_ms - start_ms_;
    if (ctx.fw)
        strncpy(r.fw, ctx.fw, sizeof(r.fw)); // sin terminador si ocupa los 16
    r.cal_id = ctx.cal_id;
    r.target = clamp_u16(cfg.target);
    r.risk_short_ppm = to_ppm(cfg.risks.short_max);
    r.risk_over_ppm = to_ppm(cfg.risks.over_max);
    r.bag_sd_cg = clamp_u16(cfg.model.sd_bag_g * 100.0);
    r.piece_lo_pct = clamp_u16(cfg.sampler.single_lo * 100.0);
    r.piece_hi_pct = clamp_u16(cfg.sampler.single_hi * 100.0);
    r.double_hi_pct = clamp_u16(cfg.sampler.double_hi * 100.0);
    r.adc_rate = ctx.adc_rate;
    r.m = m.summary.m;
    if (m.summary.m >= 2)
    {
        r.mean_cg = to_cg(m.summary.mean_g);
        r.sd_cg = to_cg(m.summary.sd_g);
        r.sd_sup_cg = to_cg(m.summary.sd_sup_g);
        r.cv_bp = clamp_u16(m.summary.cv * 10000.0);
    }
    if (m.model_valid)
    {
        r.certainty_pm = clamp_u16(m.certainty * 1000.0);
        r.max_viable = clamp_u16(m.max_viable);
        r.flags |= SESSION_MODEL_VALID;
    }
    if (m.over_capacity)
        r.flags |= SESSION_OVER_CAPACITY;
    if (m.light_pieces)
        r.flags |= SESSION_LIGHT_PIECES;
    if (abandoned)
        r.flags |= SESSION_ABANDONED;
    return sessions_.append(&r);
}

bool FieldRecorder::package(const weigh::Weighing &w, uint32_t epoch)
{
    if (session_ == 0)
        return false;
    static_assert(static_cast<int>(weigh::Verdict::INVALIDO) == static_cast<int>(PackageResult::INVALID),
                  "Verdict y PackageResult en el mismo orden");
    PackageRecord r;
    memset(&r, 0, sizeof(r));
    r.session = session_;
    r.package = w.package;
    r.attempt = w.attempt;
    r.result = static_cast<uint8_t>(w.result.verdict);
    r.epoch = epoch;
    r.net_cg = to_cg(w.net_g);
    r.k_calc = w.result.k_hat > 0 ? clamp_u16(w.result.k_hat) : 0;
    r.p_k_bp = clamp_u16(w.result.p_k_hat * 10000.0);
    r.p_short_ppm = to_ppm(w.result.p_short);
    r.p_over_ppm = to_ppm(w.result.p_over);
    r.k_real = w.k_real == weigh::K_REAL_UNKNOWN ? K_REAL_NONE : w.k_real;
    r.settle_ms = w.settle_ms;
    return packages_.append(&r);
}

void lot_record_from(const LotSummary &s, LotRecord *out)
{
    LotRecord &r = *out;
    memset(&r, 0, sizeof(r));
    const weigh::PackStats &st = s.stats;
    r.lot = s.lot;
    r.session = s.session;
    r.start_epoch = s.start_epoch;
    r.end_epoch = s.end_epoch;
    r.duration_s = s.duration_s;
    r.packages = st.packages;
    r.target = clamp_u16(s.target);
    r.pieces = st.pieces;
    if (st.weighed > 0)
    {
        r.mean_cg = to_cg(st.weight_mean_g());
        r.min_cg = to_cg(st.weight_min_g);
        r.max_cg = to_cg(st.weight_max_g);
    }
    r.conform = st.conform;
    r.corrected = st.corrected;
    r.doubtful = st.doubtful;
    r.verified = st.verified;
    r.mismatches = st.mismatches;
    r.m = s.m;
    r.unit_cg = to_cg(s.unit_g);
    r.cv_bp = clamp_u16(s.cv * 10000.0);
    if (s.interrupted)
        r.flags |= LOT_INTERRUPTED;
}

bool FieldRecorder::lot(const LotSummary &s)
{
    LotRecord r;
    lot_record_from(s, &r);
    return lots_.append(&r);
}

uint16_t FieldRecorder::last_lot()
{
    LotRecord r;
    return lots_.read_last(&r) ? r.lot : 0;
}

bool FieldRecorder::lot_exists(uint16_t lot)
{
    LotRecord r;
    const uint32_t n = lots_.count();
    for (uint32_t i = 0; i < n; i++)
        if (lots_.read(i, &r) && r.lot == lot)
            return true;
    return false;
}

RotatingLog &FieldRecorder::log(Table table)
{
    switch (table)
    {
    case Table::SESSIONS:
        return sessions_;
    case Table::PIECES:
        return pieces_;
    case Table::LOTS:
        return lots_;
    default:
        return packages_;
    }
}

bool FieldRecorder::clear(Table table)
{
    return log(table).clear();
}

bool FieldRecorder::clear_all()
{
    const bool a = sessions_.clear();
    const bool b = pieces_.clear();
    const bool c = packages_.clear();
    const bool d = lots_.clear();
    return a && b && c && d;
}

} // namespace flog

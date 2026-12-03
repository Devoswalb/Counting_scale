#include "session.h"

namespace weigh
{

SamplingSession::SamplingSession(const SessionConfig &config)
    : config_(config), stats_(0.95), sampler_(&stats_, config.sampler)
{
}

void SamplingSession::start(bool stable_now, float zero_g)
{
    first_inconsistent_ = false;
    last_event_ = SampleEvent::NONE;
    if (stable_now)
    {
        sampler_.start(zero_g);
        state_ = SessionState::ACTIVE;
    }
    else
    {
        stats_.clear();
        state_ = SessionState::WAIT_ZERO;
    }
    recompute();
}

void SamplingSession::cancel()
{
    stats_.clear();
    state_ = SessionState::IDLE;
    first_inconsistent_ = false;
    last_event_ = SampleEvent::NONE;
    recompute();
}

uint16_t SamplingSession::pieces_missing() const
{
    return stats_.count() >= config_.min_pieces ? 0 : static_cast<uint16_t>(config_.min_pieces - stats_.count());
}

SampleEvent SamplingSession::on_stable(float grams)
{
    if (state_ == SessionState::WAIT_ZERO)
    {
        sampler_.start(grams);
        state_ = SessionState::ACTIVE;
        return last_event_ = SampleEvent::NONE;
    }
    if (state_ != SessionState::ACTIVE && state_ != SessionState::PENDING)
        return SampleEvent::NONE;

    const uint16_t before = stats_.count();
    const SampleEvent ev = sampler_.on_stable(grams);
    switch (ev)
    {
    case SampleEvent::SUSPECT_DOUBLE:
    case SampleEvent::SUSPECT_RANGE:
        state_ = SessionState::PENDING;
        pending_kind_ = ev;
        break;
    case SampleEvent::FIRST_INCONSISTENT:
        first_inconsistent_ = true;
        break;
    default:
        break;
    }
    if (ev != SampleEvent::NONE && ev != SampleEvent::PENDING_DECISION)
        last_event_ = ev;
    if (stats_.count() != before)
        recompute();
    return ev;
}

bool SamplingSession::resolve(Decision decision)
{
    if (state_ != SessionState::PENDING || !sampler_.resolve(decision))
        return false;
    state_ = SessionState::ACTIVE;
    last_event_ = decision == Decision::ACCEPT ? SampleEvent::PIECE_ACCEPTED : SampleEvent::NONE;
    if (decision == Decision::ACCEPT)
        recompute();
    return true;
}

FinishResult SamplingSession::finish()
{
    if (state_ == SessionState::PENDING)
        return FinishResult::PENDING;
    if (state_ != SessionState::ACTIVE)
        return FinishResult::NOT_ACTIVE;
    if (stats_.count() < config_.min_pieces)
        return FinishResult::TOO_FEW;
    state_ = SessionState::DONE;
    recompute();
    return FinishResult::OK;
}

void SamplingSession::set_target(int32_t target)
{
    config_.target = target;
    recompute();
}

void SamplingSession::set_risks(const Risks &risks)
{
    config_.risks = risks;
    recompute();
}

void SamplingSession::set_model_config(const ModelConfig &model)
{
    config_.model = model;
    recompute();
}

void SamplingSession::set_sampler_config(const SamplerConfig &sampler)
{
    config_.sampler = sampler;
    sampler_.set_config(sampler);
}

void SamplingSession::recompute()
{
    SessionMetrics m;
    m.summary = stats_.summary();
    model_ = CountModel(m.summary, config_.model);
    m.model_valid = model_.valid();
    if (m.model_valid)
    {
        m.certainty = model_.conform_probability(config_.target, config_.risks);
        m.max_viable = model_.max_viable(config_.risks, config_.viable_probability);
        m.over_capacity =
            config_.model.bag_tare_g + config_.target * m.summary.mean_g > config_.model.capacity_g;
    }
    m.light_pieces = m.summary.m > 0 && m.summary.mean_g < config_.min_piece_weight_g;
    metrics_ = m;
}

} // namespace weigh

#include "packer.h"

#include <math.h>

namespace weigh
{

void PackCounter::set_sink(WeighingSink sink, void *ctx)
{
    sink_ = sink;
    sink_ctx_ = ctx;
}

bool PackCounter::start(const SamplingSession *session)
{
    stop();
    if (!session || session->state() != SessionState::DONE || !session->model().valid())
        return false;
    session_ = session;
    state_ = PackState::WAIT_BAG;
    package_ = 0;
    has_last_ = false;
    stats_ = PackStats();
    return true;
}

void PackCounter::bag_tared()
{
    if (state_ == PackState::WAIT_BAG)
        state_ = PackState::EMPTY;
}

void PackCounter::stop()
{
    if (state_ == PackState::LOADED)
        close_package(); // cuenta como cerrado, sin verificación
    flush();
    state_ = PackState::IDLE;
}

int32_t PackCounter::target() const
{
    return session_ ? session_->config().target : 0;
}

double PackCounter::half_piece() const
{
    return session_->metrics().summary.mean_g * 0.5;
}

uint16_t PackCounter::verify_every_now() const
{
    return boost_left_ > 0 ? verify_.boost_every : verify_.every;
}

uint32_t PackCounter::next_random()
{
    // xorshift32: suficiente para elegir paquetes al azar.
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return rng_;
}

bool PackCounter::pick_for_verification()
{
    const uint16_t every = verify_every_now();
    if (boost_left_ > 0)
        boost_left_--;
    if (every == 0)
        return false;
    return next_random() % every == 0;
}

void PackCounter::flush()
{
    if (pending_ && sink_)
        sink_(last_, sink_ctx_);
    pending_ = false;
}

void PackCounter::close_package()
{
    stats_.packages++;
    if (has_last_)
    {
        switch (last_.result.verdict)
        {
        case Verdict::CONFORME:
            stats_.conform++;
            break;
        case Verdict::FALTAN:
            stats_.missing++;
            break;
        case Verdict::SOBRAN:
            stats_.extra++;
            break;
        case Verdict::DUDOSO:
            stats_.doubtful++;
            break;
        default:
            stats_.invalid++;
            break;
        }
        if (last_.attempt > 1)
            stats_.corrected++;
        // Peso y piezas del lote: la última pesada (si se verifica, las piezas
        // se corrigen con el conteo manual en submit_k_real).
        const float w = last_.net_g;
        if (stats_.weighed++ == 0)
            stats_.weight_min_g = stats_.weight_max_g = w;
        if (w < stats_.weight_min_g)
            stats_.weight_min_g = w;
        if (w > stats_.weight_max_g)
            stats_.weight_max_g = w;
        stats_.weight_sum_g += w;
        if (last_.result.k_hat > 0)
            stats_.pieces += static_cast<uint32_t>(last_.result.k_hat);
    }
}

PackEvent PackCounter::on_stable(float net_g, uint16_t settle_ms)
{
    if (state_ == PackState::IDLE || state_ == PackState::WAIT_BAG || state_ == PackState::VERIFY)
        return PackEvent::NONE;
    if (session_->state() != SessionState::DONE)
    {
        stop();
        return PackEvent::SESSION_LOST;
    }

    const double half = half_piece();
    if (state_ == PackState::EMPTY)
    {
        if (net_g < half)
            return PackEvent::NONE;
        package_++;
        state_ = PackState::LOADED;
        has_last_ = false;
    }
    else if (net_g < half)
    {
        // Paquete retirado.
        close_package();
        if (pick_for_verification())
        {
            state_ = PackState::VERIFY; // la pesada se entrega con el conteo manual
            return PackEvent::VERIFY_REQUEST;
        }
        flush();
        state_ = PackState::EMPTY;
        return PackEvent::CLOSED;
    }
    else if (has_last_ && fabs(net_g - last_.net_g) < half)
    {
        return PackEvent::NONE; // misma pesada (deriva o lectura repetida)
    }

    flush(); // la pesada anterior del mismo paquete ya no cambia
    Weighing w;
    w.package = package_;
    w.attempt = has_last_ ? static_cast<uint8_t>(last_.attempt < 255 ? last_.attempt + 1 : 255) : 1;
    w.net_g = net_g;
    w.result = session_->model().evaluate(net_g, session_->config().target, session_->config().risks);
    w.settle_ms = settle_ms;
    last_ = w;
    has_last_ = true;
    pending_ = true;
    return PackEvent::WEIGHED;
}

PackEvent PackCounter::submit_k_real(uint16_t k)
{
    if (state_ != PackState::VERIFY)
        return PackEvent::NONE;
    last_.k_real = k;
    const uint32_t calc = last_.result.k_hat > 0 ? static_cast<uint32_t>(last_.result.k_hat) : 0;
    stats_.pieces = stats_.pieces - calc + k;
    flush();
    state_ = PackState::EMPTY;
    stats_.verified++;
    if (static_cast<int32_t>(k) == last_.result.k_hat)
        return PackEvent::VERIFY_OK;
    stats_.mismatches++;
    boost_left_ = verify_.boost_span;
    return PackEvent::VERIFY_MISMATCH;
}

} // namespace weigh

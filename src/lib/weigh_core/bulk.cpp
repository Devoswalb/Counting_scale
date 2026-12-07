#include "bulk.h"

#include <math.h>

#include "sample_stats.h"

namespace weigh
{

namespace
{
const double TWO_PI = 6.283185307179586;
const double SPAN_SD = 8.0;       // más allá de 8 desviaciones: peso despreciable
const double POSTERIOR_MAX_SD = 5.0; // con más dispersión, aproximación normal
const int32_t MAX_SAMPLE = 60000; // la muestra cabe en uint16_t
} // namespace

void BulkCounter::start()
{
    state_ = BulkState::WAIT_ZERO;
    n_ = 0;
    w_ref_ = 0.0;
    enlargements_ = 0;
    estimate_ = BulkEstimate();
    reached_ = false;
}

void BulkCounter::tared()
{
    if (state_ == BulkState::WAIT_ZERO)
        state_ = BulkState::WAIT_SAMPLE;
}

void BulkCounter::stop()
{
    state_ = BulkState::IDLE;
}

SampleCheck BulkCounter::set_sample(uint16_t n, double net_g)
{
    if (state_ != BulkState::WAIT_SAMPLE)
        return SampleCheck::NOT_WAITING;
    if (n == 0)
        return SampleCheck::BAD_COUNT;
    if (!(net_g / n >= config_.sd_scale_g) || net_g > config_.capacity_g)
        return SampleCheck::TOO_LIGHT;
    n_ = n;
    w_ref_ = net_g;
    enlargements_ = 0;
    state_ = BulkState::COUNTING;
    estimate_ = evaluate(net_g);
    reached_ = status_of(estimate_) == TargetStatus::REACHED;
    return SampleCheck::OK;
}

double BulkCounter::variance(int32_t k) const
{
    if (n_ == 0)
        return 0.0;
    const double mu = piece_g();
    const double sd_piece = config_.cv * mu;
    const double kd = k;
    const double ratio = kd / n_;
    return kd * sd_piece * sd_piece * (1.0 + ratio) +
           config_.sd_scale_g * config_.sd_scale_g * (1.0 + ratio * ratio);
}

int32_t BulkCounter::k_max() const
{
    const double mu = piece_g();
    return mu > 0.0 ? static_cast<int32_t>(floor(config_.capacity_g / mu)) : 0;
}

double BulkCounter::piece_rel_error() const
{
    if (n_ == 0 || w_ref_ <= 0.0)
        return 0.0;
    const double scale_rel = config_.sd_scale_g / w_ref_;
    return sqrt(config_.cv * config_.cv / n_ + scale_rel * scale_rel);
}

BulkEstimate BulkCounter::evaluate(double net_g) const
{
    BulkEstimate e;
    e.net_g = static_cast<float>(net_g);
    const double mu = piece_g();
    if (n_ == 0 || !(net_g >= 0.5 * mu) || net_g > config_.capacity_g)
        return e;

    const double z = normal_quantile(0.5 + 0.5 * config_.interval);
    const double center = net_g / mu;
    int32_t k0 = static_cast<int32_t>(floor(center + 0.5));
    if (k0 < 1)
        k0 = 1;
    const double sd_k0 = sqrt(variance(k0)) / mu;
    e.valid = true;

    if (sd_k0 > POSTERIOR_MAX_SD)
    {
        // Montón grande: la cantidad es una estimación con margen.
        e.k_hat = k0;
        e.p_k_hat = 2.0 * normal_cdf(0.5 / sd_k0) - 1.0;
        e.margin = static_cast<int32_t>(floor(z * sd_k0 + 0.5));
        return e;
    }

    // Distribución de k dado W (inicial uniforme entre 1 y k_max).
    const int32_t span = static_cast<int32_t>(ceil(SPAN_SD * sd_k0)) + 2;
    const int32_t kmax = k_max();
    const int32_t lo = k0 - span < 1 ? 1 : k0 - span;
    const int32_t hi = k0 + span > kmax ? kmax : k0 + span;
    double logw_max = -INFINITY;
    int32_t k_hat = k0;
    for (int32_t k = lo; k <= hi; k++)
    {
        const double v = variance(k);
        const double d = net_g - k * mu;
        const double logw = -0.5 * log(TWO_PI * v) - d * d / (2.0 * v);
        if (logw > logw_max)
        {
            logw_max = logw;
            k_hat = k;
        }
    }
    double total = 0.0, at_hat = 0.0;
    for (int32_t k = lo; k <= hi; k++)
    {
        const double v = variance(k);
        const double d = net_g - k * mu;
        const double w = exp(-0.5 * log(TWO_PI * v) - d * d / (2.0 * v) - logw_max);
        total += w;
        if (k == k_hat)
            at_hat = w;
    }
    e.k_hat = k_hat;
    e.p_k_hat = total > 0.0 ? at_hat / total : 0.0;
    e.margin = static_cast<int32_t>(floor(z * sqrt(variance(k_hat)) / mu + 0.5));
    return e;
}

TargetStatus BulkCounter::status_of(const BulkEstimate &e) const
{
    if (config_.target <= 0 || !e.valid)
        return TargetStatus::NONE;
    if (e.k_hat < config_.target)
        return TargetStatus::BELOW;
    if (e.k_hat - e.margin >= config_.target)
        return TargetStatus::REACHED;
    return TargetStatus::CLOSE;
}

int32_t BulkCounter::enlarge_limit() const
{
    if (n_ == 0)
        return 0;
    // P(k̂ correcta) ≈ 2Φ(0,5 / σ_k) − 1 ≥ absorb_p  ⇔  σ_k ≤ 0,5 / z.
    const double sd_max = 0.5 / normal_quantile(0.5 + 0.5 * config_.absorb_p);
    const double mu = piece_g();
    const int32_t top = k_max() < MAX_SAMPLE ? k_max() : MAX_SAMPLE;
    if (top <= n_ || sqrt(variance(n_ + 1)) / mu > sd_max)
        return n_;
    int32_t good = n_ + 1, bad = top + 1; // v(k) crece con k: búsqueda binaria
    while (bad - good > 1)
    {
        const int32_t mid = good + (bad - good) / 2;
        (sqrt(variance(mid)) / mu <= sd_max ? good : bad) = mid;
    }
    return good;
}

BulkEvent BulkCounter::on_stable(float net_g)
{
    if (state_ != BulkState::COUNTING)
        return BulkEvent::NONE;

    BulkEstimate e = evaluate(net_g);
    if (!e.valid)
    {
        estimate_ = e;
        if (net_g < 0.5 * piece_g())
        {
            reached_ = false; // bandeja vacía: empieza otro montón
            return BulkEvent::EMPTY;
        }
        return BulkEvent::ESTIMATE; // fuera de la capacidad
    }

    BulkEvent ev = BulkEvent::ESTIMATE;
    if (e.k_hat > n_ && e.k_hat <= MAX_SAMPLE && e.p_k_hat >= config_.absorb_p)
    {
        n_ = static_cast<uint16_t>(e.k_hat);
        w_ref_ = net_g;
        enlargements_++;
        e = evaluate(net_g);
        ev = BulkEvent::ENLARGED;
    }
    estimate_ = e;

    const TargetStatus st = status_of(e);
    if (st == TargetStatus::REACHED && !reached_)
    {
        reached_ = true;
        ev = BulkEvent::TARGET_REACHED;
    }
    else if (st == TargetStatus::BELOW)
        reached_ = false;
    return ev;
}

} // namespace weigh

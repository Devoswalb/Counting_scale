#include "count_model.h"

#include <math.h>

namespace weigh
{

namespace
{
const double TWO_PI = 6.283185307179586;
const double SPAN_SD = 8.0;  // cantidades más allá de 8 desviaciones: peso despreciable
const int BISECTION_STEPS = 40;
} // namespace

CountModel::CountModel(const SampleSummary &sample, const ModelConfig &config)
{
    valid_ = sample.m >= 2 && sample.mean_g > 0.0 && sample.sd_sup_g > 0.0 && isfinite(sample.sd_sup_g);
    if (!valid_)
        return;
    mean_ = sample.mean_g;
    var_piece_ = sample.sd_sup_g * sample.sd_sup_g;
    m_ = sample.m;
    var_fixed_ = config.sd_bag_g * config.sd_bag_g + config.sd_scale_g * config.sd_scale_g;
    const double usable = config.capacity_g - config.bag_tare_g;
    k_max_ = usable > 0.0 ? static_cast<int32_t>(floor(usable / mean_)) : 0;
    if (k_max_ < 1)
        valid_ = false;
}

double CountModel::variance(int32_t k) const
{
    const double kd = k;
    return kd * var_piece_ * (1.0 + kd / m_) + var_fixed_;
}

PackResult CountModel::evaluate(double net_g, int32_t target, const Risks &risks) const
{
    PackResult r;
    if (!valid_ || net_g <= 0.0 || target < 1)
        return r;
    const double center = net_g / mean_;
    if (center > k_max_ + 0.5)
        return r; // más peso del que cabe en la célula

    // Solo las cantidades con peso apreciable.
    int32_t k0 = static_cast<int32_t>(floor(center + 0.5));
    if (k0 < 1)
        k0 = 1;
    const double sd_k = sqrt(variance(k0 + 1)) / mean_;
    const int32_t span = static_cast<int32_t>(ceil(SPAN_SD * sd_k)) + 2;
    const int32_t lo = k0 - span < 1 ? 1 : k0 - span;
    const int32_t hi = k0 + span > k_max_ ? k_max_ : k0 + span;

    // Logaritmo de cada término, para no perder precisión en las colas.
    double logw_max = -INFINITY;
    int32_t k_hat = lo;
    for (int32_t k = lo; k <= hi; k++)
    {
        const double v = variance(k);
        const double d = net_g - k * mean_;
        const double logw = -0.5 * log(TWO_PI * v) - d * d / (2.0 * v);
        if (logw > logw_max)
        {
            logw_max = logw;
            k_hat = k;
        }
    }
    double total = 0.0, below = 0.0, above = 0.0, at_hat = 0.0;
    for (int32_t k = lo; k <= hi; k++)
    {
        const double v = variance(k);
        const double d = net_g - k * mean_;
        const double w = exp(-0.5 * log(TWO_PI * v) - d * d / (2.0 * v) - logw_max);
        total += w;
        if (k < target)
            below += w;
        else if (k > target)
            above += w;
        if (k == k_hat)
            at_hat = w;
    }

    r.k_hat = k_hat;
    r.p_k_hat = at_hat / total;
    r.p_short = below / total;
    r.p_over = above / total;
    r.correction = target - k_hat;
    if (k_hat < target)
        r.verdict = Verdict::FALTAN;
    else if (k_hat > target)
        r.verdict = Verdict::SOBRAN;
    else if (r.p_short <= risks.short_max && r.p_over <= risks.over_max)
        r.verdict = Verdict::CONFORME;
    else
        r.verdict = Verdict::DUDOSO;
    return r;
}

bool CountModel::accepted(double net_g, int32_t target, const Risks &risks) const
{
    return evaluate(net_g, target, risks).verdict == Verdict::CONFORME;
}

double CountModel::conform_probability(int32_t target, const Risks &risks) const
{
    if (!valid_ || target < 1 || target > k_max_)
        return 0.0;
    const double center = target * mean_;
    const double sd = sqrt(variance(target));
    if (!accepted(center, target, risks))
        return 0.0;

    // La zona aceptada es un intervalo alrededor de target·μ̂: buscar sus
    // extremos por bisección a cada lado.
    double in = center, out = center - 12.0 * sd;
    if (out < 0.0)
        out = 0.0;
    for (int i = 0; i < BISECTION_STEPS; i++)
    {
        const double mid = 0.5 * (in + out);
        (accepted(mid, target, risks) ? in : out) = mid;
    }
    const double lower = in;

    in = center;
    out = center + 12.0 * sd;
    for (int i = 0; i < BISECTION_STEPS; i++)
    {
        const double mid = 0.5 * (in + out);
        (accepted(mid, target, risks) ? in : out) = mid;
    }
    const double upper = in;

    return normal_cdf((upper - center) / sd) - normal_cdf((lower - center) / sd);
}

int32_t CountModel::max_viable(const Risks &risks, double min_probability) const
{
    // La probabilidad baja al crecer el paquete: búsqueda binaria del último
    // objetivo que la alcanza (unas log2(k_max) evaluaciones; en el ESP32 cada
    // una cuesta del orden de milisegundos).
    if (!valid_ || conform_probability(1, risks) < min_probability)
        return 0;
    int32_t good = 1, bad = k_max_ + 1;
    while (bad - good > 1)
    {
        const int32_t mid = good + (bad - good) / 2;
        (conform_probability(mid, risks) >= min_probability ? good : bad) = mid;
    }
    return good;
}

} // namespace weigh

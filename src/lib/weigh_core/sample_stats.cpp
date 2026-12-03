#include "sample_stats.h"

#include <math.h>
#include <string.h>

namespace weigh
{

double normal_cdf(double z)
{
    return 0.5 * erfc(-z / sqrt(2.0));
}

double normal_quantile(double p)
{
    if (p <= 0.0)
        return -INFINITY;
    if (p >= 1.0)
        return INFINITY;

    static const double a[] = {-3.969683028665376e+01, 2.209460984245205e+02, -2.759285104469687e+02,
                               1.383577518672690e+02, -3.066479806614716e+01, 2.506628277459239e+00};
    static const double b[] = {-5.447609879822406e+01, 1.615858368580409e+02, -1.556989798598866e+02,
                               6.680131188771972e+01, -1.328068155288572e+01};
    static const double c[] = {-7.784894002430293e-03, -3.223964580411365e-01, -2.400758277161838e+00,
                               -2.549732539343734e+00, 4.374664141464968e+00, 2.938163982698783e+00};
    static const double d[] = {7.784695709041462e-03, 3.224671290700398e-01, 2.445134137142996e+00,
                               3.754408661907416e+00};
    const double low = 0.02425;

    if (p < low)
    {
        const double q = sqrt(-2.0 * log(p));
        return (((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) /
               ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1.0);
    }
    if (p > 1.0 - low)
    {
        const double q = sqrt(-2.0 * log(1.0 - p));
        return -(((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) /
               ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1.0);
    }
    const double q = p - 0.5;
    const double r = q * q;
    return (((((a[0] * r + a[1]) * r + a[2]) * r + a[3]) * r + a[4]) * r + a[5]) * q /
           (((((b[0] * r + b[1]) * r + b[2]) * r + b[3]) * r + b[4]) * r + 1.0);
}

double sigma_upper(double sd, uint16_t m, double confidence)
{
    if (m < 2 || sd <= 0.0)
        return 0.0;
    const double df = m - 1.0;
    const double z = normal_quantile(1.0 - confidence); // negativo: cuantil inferior
    const double t = 1.0 - 2.0 / (9.0 * df) + z * sqrt(2.0 / (9.0 * df));
    const double chi2_low = df * t * t * t;
    if (chi2_low <= 0.0)
        return INFINITY;
    return sd * sqrt(df / chi2_low);
}

SampleStats::SampleStats(double confidence) : confidence_(confidence)
{
    clear();
}

void SampleStats::clear()
{
    count_ = 0;
}

bool SampleStats::add(float grams)
{
    if (count_ >= CAPACITY)
        return false;
    weights_[count_++] = grams;
    return true;
}

bool SampleStats::remove_last()
{
    if (count_ == 0)
        return false;
    count_--;
    return true;
}

double SampleStats::median() const
{
    if (count_ == 0)
        return 0.0;
    // Ordenación por inserción de una copia: m ≤ 500, se llama poco.
    static float sorted[CAPACITY];
    memcpy(sorted, weights_, count_ * sizeof(float));
    for (uint16_t i = 1; i < count_; i++)
    {
        const float v = sorted[i];
        int j = i - 1;
        while (j >= 0 && sorted[j] > v)
        {
            sorted[j + 1] = sorted[j];
            j--;
        }
        sorted[j + 1] = v;
    }
    const uint16_t mid = count_ / 2;
    return (count_ % 2) ? sorted[mid] : 0.5 * (static_cast<double>(sorted[mid - 1]) + sorted[mid]);
}

SampleSummary SampleStats::summary() const
{
    SampleSummary s;
    s.m = count_;
    if (count_ == 0)
        return s;

    // Dos pasadas: media y luego suma de cuadrados (estable numéricamente).
    double sum = 0.0;
    s.min_g = s.max_g = weights_[0];
    for (uint16_t i = 0; i < count_; i++)
    {
        sum += weights_[i];
        if (weights_[i] < s.min_g)
            s.min_g = weights_[i];
        if (weights_[i] > s.max_g)
            s.max_g = weights_[i];
    }
    s.mean_g = sum / count_;
    if (count_ >= 2)
    {
        double ss = 0.0;
        for (uint16_t i = 0; i < count_; i++)
        {
            const double d = weights_[i] - s.mean_g;
            ss += d * d;
        }
        s.sd_g = sqrt(ss / (count_ - 1));
        s.sd_sup_g = sigma_upper(s.sd_g, count_, confidence_);
    }
    s.cv = s.mean_g > 0.0 ? s.sd_g / s.mean_g : 0.0;
    s.median_g = median();
    return s;
}

} // namespace weigh

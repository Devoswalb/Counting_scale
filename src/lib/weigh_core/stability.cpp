#include "stability.h"

namespace weigh
{

StabilityDetector::StabilityDetector(const StabilityConfig &config) : config_(config)
{
    reset();
}

void StabilityDetector::reset()
{
    head_ = 0;
    count_ = 0;
    stable_ = false;
    stable_value_ = 0.0f;
    stable_since_ = 0;
}

bool StabilityDetector::add(uint32_t t_ms, float grams)
{
    // Guardar la muestra; si el búfer está lleno se pierde la más antigua.
    const uint8_t tail = static_cast<uint8_t>((head_ + count_) % CAPACITY);
    t_[tail] = t_ms;
    g_[tail] = grams;
    if (count_ < CAPACITY)
        count_++;
    else
        head_ = static_cast<uint8_t>((head_ + 1) % CAPACITY);

    // Descartar las muestras que quedan fuera de la ventana, conservando la
    // primera anterior a ella: así la ventana cubre al menos window_ms.
    while (count_ > 1)
    {
        const uint8_t second = static_cast<uint8_t>((head_ + 1) % CAPACITY);
        if (t_ms - t_[second] < config_.window_ms)
            break;
        head_ = second;
        count_--;
    }

    float mean = 0.0f;
    const bool now_stable = window_stable(t_ms, &mean);
    const bool became_stable = now_stable && !stable_;
    if (became_stable)
    {
        stable_value_ = mean;
        stable_since_ = t_ms;
    }
    stable_ = now_stable;
    return became_stable;
}

bool StabilityDetector::window_stable(uint32_t now, float *mean) const
{
    if (count_ < config_.min_samples)
        return false;
    if (now - t_[head_] < config_.window_ms)
        return false;

    float lo = g_[head_], hi = g_[head_];
    double sum = 0.0;
    for (uint8_t i = 0; i < count_; i++)
    {
        const float v = g_[(head_ + i) % CAPACITY];
        if (v < lo)
            lo = v;
        if (v > hi)
            hi = v;
        sum += v;
    }
    if (hi - lo > config_.band_g)
        return false;
    *mean = static_cast<float>(sum / count_);
    return true;
}

} // namespace weigh

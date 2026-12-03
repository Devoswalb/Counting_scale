#include "sampler.h"

#include <math.h>

namespace weigh
{

Sampler::Sampler(SampleStats *stats, const SamplerConfig &config) : stats_(stats), config_(config)
{
}

void Sampler::start(float zero_g)
{
    stats_->clear();
    zero_g_ = last_g_ = zero_g;
    tray_off_ = false;
    pending_ = false;
    pending_g_ = last_delta_ = 0.0f;
}

SampleEvent Sampler::on_stable(float grams)
{
    const float rel = grams - zero_g_;
    const float delta = grams - last_g_;
    last_delta_ = delta;

    // Bandeja retirada: esperar a que vuelva.
    if (rel < -config_.zero_band_g)
    {
        last_g_ = grams;
        if (tray_off_)
            return SampleEvent::NONE;
        tray_off_ = true;
        return SampleEvent::TRAY_OFF;
    }

    // De vuelta al cero (o muy cerca) desde más arriba o desde fuera: vaciada.
    if (fabsf(rel) <= config_.zero_band_g)
    {
        const bool was_away = tray_off_ || last_g_ - zero_g_ > config_.zero_band_g;
        tray_off_ = false;
        zero_g_ = grams; // seguir la deriva del cero
        last_g_ = grams;
        if (was_away && !pending_)
            return SampleEvent::TRAY_EMPTIED;
        return SampleEvent::NONE;
    }

    if (tray_off_)
    {
        // Volvió con peso encima: no se puede saber qué cambió. Nuevo cero
        // implícito: la lectura actual pasa a ser la referencia de los saltos.
        tray_off_ = false;
        last_g_ = grams;
        return SampleEvent::REMOVAL_UNMATCHED;
    }

    if (pending_)
    {
        last_g_ = grams;
        return SampleEvent::PENDING_DECISION;
    }

    if (fabsf(delta) < config_.min_piece_g)
        return SampleEvent::NONE; // misma meseta; last_g_ no cambia para no acumular deriva

    last_g_ = grams;
    if (delta > 0.0f)
        return add_piece(delta);

    // Salto negativo sin llegar al cero.
    const float removed = -delta;
    if (stats_->count() > 0)
    {
        const float last = stats_->last();
        if (removed >= config_.single_lo * last && removed <= config_.single_hi * last)
        {
            stats_->remove_last();
            return SampleEvent::PIECE_REMOVED;
        }
    }
    return SampleEvent::REMOVAL_UNMATCHED;
}

SampleEvent Sampler::add_piece(float grams)
{
    const uint16_t n = stats_->count();
    if (n < config_.reference_pieces)
    {
        stats_->add(grams);
        if (n + 1 == config_.reference_pieces)
        {
            float lo = stats_->at(0), hi = stats_->at(0);
            for (uint16_t i = 1; i < stats_->count(); i++)
            {
                if (stats_->at(i) < lo)
                    lo = stats_->at(i);
                if (stats_->at(i) > hi)
                    hi = stats_->at(i);
            }
            if (lo <= 0.0f || hi / lo > config_.first_ratio_max)
                return SampleEvent::FIRST_INCONSISTENT;
        }
        return SampleEvent::PIECE_ACCEPTED;
    }

    const double ratio = grams / stats_->median();
    if (ratio >= config_.single_lo && ratio <= config_.single_hi)
    {
        stats_->add(grams);
        return SampleEvent::PIECE_ACCEPTED;
    }
    pending_ = true;
    pending_g_ = grams;
    return (ratio > config_.single_hi && ratio <= config_.double_hi) ? SampleEvent::SUSPECT_DOUBLE
                                                                     : SampleEvent::SUSPECT_RANGE;
}

bool Sampler::resolve(Decision decision)
{
    if (!pending_)
        return false;
    if (decision == Decision::ACCEPT)
        stats_->add(pending_g_);
    pending_ = false;
    pending_g_ = 0.0f;
    return true;
}

} // namespace weigh

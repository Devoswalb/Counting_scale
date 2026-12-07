#include "bulk_screen.h"

#include <stdarg.h>
#include <stdio.h>

using weigh::BulkCounter;
using weigh::BulkState;
using weigh::TargetStatus;

namespace
{
const size_t W = SAMPLING_SCREEN_WIDTH + 1;

#if defined(__GNUC__)
__attribute__((format(printf, 2, 3)))
#endif
void put(char *line, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(line, W, format, args);
    va_end(args);
}

double shown_percent(double p)
{
    const double pct = p * 100.0;
    return (pct > 99.9 && p < 1.0) ? 99.9 : pct;
}

void counting_lines(const BulkCounter &c, char lines[SAMPLING_SCREEN_LINES][SAMPLING_SCREEN_WIDTH + 1])
{
    const weigh::BulkEstimate &e = c.estimate();
    const int32_t target = c.config().target;
    put(lines[0], "Muestra %u pz", static_cast<unsigned>(c.sample_pieces()));

    if (!e.valid)
        put(lines[1], e.net_g < 0.5 * c.piece_g() ? "Bandeja vacia" : "Fuera de rango");
    else if (e.margin == 0)
        put(lines[1], "%ld pz %.1f%%", static_cast<long>(e.k_hat), shown_percent(e.p_k_hat));
    else
        put(lines[1], "~%ld +-%ld pz", static_cast<long>(e.k_hat), static_cast<long>(e.margin));

    switch (c.status_of(e))
    {
    case TargetStatus::BELOW:
        put(lines[2], "Faltan %ld de %ld", static_cast<long>(target - e.k_hat), static_cast<long>(target));
        break;
    case TargetStatus::REACHED:
        if (e.k_hat > target)
            put(lines[2], "OBJETIVO OK +%ld", static_cast<long>(e.k_hat - target));
        else
            put(lines[2], "OBJETIVO OK");
        break;
    case TargetStatus::CLOSE:
        put(lines[2], "Asegurar: +%ld pz", static_cast<long>(target + e.margin - e.k_hat));
        break;
    default:
        put(lines[2], "%.2f g", static_cast<double>(e.net_g));
        break;
    }

    const int32_t limit = c.enlarge_limit();
    if (limit > c.sample_pieces())
        put(lines[3], "Anada hasta %ld pz", static_cast<long>(limit));
    else
        put(lines[3], "Pieza %.4f g", c.piece_g());
}
} // namespace

void bulk_screen_format(const BulkCounter &c, uint16_t n_entry,
                        char lines[SAMPLING_SCREEN_LINES][SAMPLING_SCREEN_WIDTH + 1])
{
    for (int i = 0; i < SAMPLING_SCREEN_LINES; i++)
        lines[i][0] = '\0';

    switch (c.state())
    {
    case BulkState::IDLE:
        put(lines[0], "Granel");
        put(lines[1], "Detenido");
        break;
    case BulkState::WAIT_ZERO:
        put(lines[0], "Granel");
        put(lines[1], "Vacie la bandeja");
        put(lines[2], "Pulsar: tarar");
        break;
    case BulkState::WAIT_SAMPLE:
        put(lines[0], "Granel: muestra");
        put(lines[1], "Ponga %u piezas", static_cast<unsigned>(n_entry));
        put(lines[2], "Girar: cambiar");
        put(lines[3], "Pulsar: tomar");
        break;
    case BulkState::COUNTING:
        counting_lines(c, lines);
        break;
    }
}

#include "packing_screen.h"

#include <stdarg.h>
#include <stdio.h>

using weigh::PackCounter;
using weigh::PackState;
using weigh::Verdict;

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

void verify_line(const PackCounter &c, char *line)
{
    const uint16_t every = c.verify_every_now();
    if (every == 0)
        put(line, "Sin verificacion");
    else if (c.boost_left() > 0)
        put(line, "Verif 1/%u (fallo)", static_cast<unsigned>(every));
    else
        put(line, "Verif 1/%u", static_cast<unsigned>(every));
}

void result_lines(const PackCounter &c, char lines[SAMPLING_SCREEN_LINES][SAMPLING_SCREEN_WIDTH + 1])
{
    const weigh::Weighing &w = c.last();
    const weigh::PackResult &r = w.result;
    put(lines[0], "Paq %u/%u Obj %ld", static_cast<unsigned>(w.package), static_cast<unsigned>(w.attempt),
        static_cast<long>(c.target()));
    switch (r.verdict)
    {
    case Verdict::CONFORME:
        put(lines[1], "**** CONFORME ****");
        break;
    case Verdict::FALTAN:
        put(lines[1], "FALTAN %ld", static_cast<long>(r.correction));
        break;
    case Verdict::SOBRAN:
        put(lines[1], "SOBRAN %ld", static_cast<long>(-r.correction));
        break;
    case Verdict::DUDOSO:
        put(lines[1], "DUDOSO: revisar");
        break;
    default:
        put(lines[1], "PESO NO VALIDO");
        break;
    }
    if (r.verdict == Verdict::INVALIDO)
        put(lines[2], "Revise el paquete");
    else
        put(lines[2], "%ld pz  %.1f%%", static_cast<long>(r.k_hat), shown_percent(r.p_k_hat));
    put(lines[3], "%.1f g", static_cast<double>(w.net_g));
}
} // namespace

void packing_screen_format(const PackCounter &c, uint16_t k_entry,
                           char lines[SAMPLING_SCREEN_LINES][SAMPLING_SCREEN_WIDTH + 1])
{
    for (int i = 0; i < SAMPLING_SCREEN_LINES; i++)
        lines[i][0] = '\0';

    switch (c.state())
    {
    case PackState::IDLE:
        put(lines[0], "Conteo");
        put(lines[1], "Detenido");
        break;
    case PackState::WAIT_BAG:
        put(lines[0], "Conteo obj %ld", static_cast<long>(c.target()));
        put(lines[1], "Ponga bolsa vacia");
        put(lines[2], "Pulsar: tarar");
        break;
    case PackState::EMPTY:
    {
        const weigh::PackStats &s = c.stats();
        put(lines[0], "Paq %u Obj %ld", static_cast<unsigned>(c.package() + 1), static_cast<long>(c.target()));
        put(lines[1], "Ponga el paquete");
        put(lines[2], "C%u F%u S%u D%u", static_cast<unsigned>(s.conform), static_cast<unsigned>(s.missing),
            static_cast<unsigned>(s.extra), static_cast<unsigned>(s.doubtful + s.invalid));
        verify_line(c, lines[3]);
        break;
    }
    case PackState::LOADED:
        result_lines(c, lines);
        break;
    case PackState::VERIFY:
        put(lines[0], "VERIFICAR paq %u", static_cast<unsigned>(c.package()));
        put(lines[1], "Cuente a mano");
        put(lines[2], "Piezas: %u", static_cast<unsigned>(k_entry));
        put(lines[3], "Girar y pulsar");
        break;
    }
}

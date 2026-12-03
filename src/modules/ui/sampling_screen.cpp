#include "sampling_screen.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

using weigh::SampleEvent;
using weigh::SamplingSession;
using weigh::SessionMetrics;
using weigh::SessionState;

namespace
{
const size_t W = SAMPLING_SCREEN_WIDTH + 1;

// Escribe una línea recortada a 20 caracteres (el recorte es intencionado).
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

// Certeza en %, sin mostrar 100,0 % salvo que lo sea.
void format_percent(char *out, double p)
{
    double pct = p * 100.0;
    if (pct > 99.9 && p < 1.0)
        pct = 99.9;
    put(out, "%.1f%%", pct);
}

void header(const SamplingSession &s, char *line)
{
    put(line, "Piezas %u Obj %ld", static_cast<unsigned>(s.pieces()),
             static_cast<long>(s.config().target));
}

// Media y CV, o qué hacer mientras no hay estadística.
void stats_line(const SessionMetrics &m, char *line)
{
    if (m.summary.m < 2)
        put(line, "Ponga piezas 1 a 1");
    else
        put(line, "Med %.2fg CV %.1f%%", m.summary.mean_g, m.summary.cv * 100.0);
}

void certainty_line(const SamplingSession &s, char *line)
{
    char pct[W];
    format_percent(pct, s.metrics().certainty);
    put(line, "Certeza obj %s", pct);
}

// Última línea: avisos por orden de importancia, o la cantidad máxima viable.
void status_line(const SamplingSession &s, char *line)
{
    const SessionMetrics &m = s.metrics();
    if (s.first_inconsistent())
        put(line, "1as piezas: repetir");
    else if (s.pieces_missing() > 0)
        put(line, "Faltan %u (min %u)", static_cast<unsigned>(s.pieces_missing()),
                 static_cast<unsigned>(s.config().min_pieces));
    else if (m.over_capacity)
        put(line, "Obj excede %.0f g", s.config().model.capacity_g);
    else if (m.light_pieces)
        put(line, "Piezas < %.0f g", static_cast<double>(s.config().min_piece_weight_g));
    else
        put(line, "Max viable %ld", static_cast<long>(m.max_viable));
}
} // namespace

void sampling_screen_format(const SamplingSession &s, char lines[SAMPLING_SCREEN_LINES][SAMPLING_SCREEN_WIDTH + 1])
{
    for (int i = 0; i < SAMPLING_SCREEN_LINES; i++)
        lines[i][0] = '\0';

    switch (s.state())
    {
    case SessionState::IDLE:
        put(lines[0], "Muestreo");
        put(lines[1], "Sin muestra");
        break;
    case SessionState::WAIT_ZERO:
        put(lines[0], "Muestreo");
        put(lines[1], "Esperando lectura");
        put(lines[2], "estable de la");
        put(lines[3], "bandeja vacia");
        break;
    case SessionState::ACTIVE:
        header(s, lines[0]);
        stats_line(s.metrics(), lines[1]);
        certainty_line(s, lines[2]);
        status_line(s, lines[3]);
        break;
    case SessionState::PENDING:
        header(s, lines[0]);
        put(lines[1], "%s %.1f g", s.pending_kind() == SampleEvent::SUSPECT_DOUBLE ? "Doble?" : "Fuera rango",
                 static_cast<double>(s.pending_weight()));
        put(lines[2], "Pulsar: descartar");
        put(lines[3], "Mantener: contar");
        break;
    case SessionState::DONE:
    {
        const SessionMetrics &m = s.metrics();
        put(lines[0], "Muestreo terminado");
        put(lines[1], "n=%u CV %.1f%%", static_cast<unsigned>(m.summary.m), m.summary.cv * 100.0);
        char pct[W];
        format_percent(pct, m.certainty);
        put(lines[2], "Obj %ld: %s", static_cast<long>(s.config().target), pct);
        status_line(s, lines[3]);
        break;
    }
    }
}

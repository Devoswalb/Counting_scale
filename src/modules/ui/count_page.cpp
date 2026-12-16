#include "count_page.h"

#include <stdio.h>
#include <string.h>
#include "menu_format.h"
#include "page_format.h"

using weigh::PackCounter;
using weigh::PackState;
using weigh::SampleEvent;
using weigh::SamplingSession;
using weigh::SessionMetrics;
using weigh::SessionState;
using weigh::Verdict;

CountStage count_stage(const SamplingSession &s, const PackCounter &p, bool lot_pending)
{
    if (lot_pending)
        return CountStage::LOT;
    switch (p.state())
    {
    case PackState::WAIT_BAG:
        return CountStage::BAG;
    case PackState::EMPTY:
        return CountStage::WAIT_PACKAGE;
    case PackState::LOADED:
        return CountStage::PACKAGE;
    case PackState::VERIFY:
        return CountStage::VERIFY;
    default:
        break;
    }
    switch (s.state())
    {
    case SessionState::WAIT_ZERO:
    case SessionState::ACTIVE:
        return CountStage::SAMPLING;
    case SessionState::PENDING:
        return CountStage::QUESTION;
    case SessionState::DONE:
        return CountStage::SAMPLED;
    default:
        return CountStage::NO_SAMPLE;
    }
}

namespace
{
void certainty(const SamplingSession &s, char *status)
{
    page_line(status, "Certeza %.1f%%", page_percent(s.metrics().certainty));
}

void number(MenuView *view, long n, const char *unit, bool hl = false)
{
    char text[12];
    snprintf(text, sizeof(text), "%ld", n);
    page_big(view, text, unit, hl);
}

// Detalle del muestreo en curso: el CV a la izquierda (se actualiza con cada
// pieza; hacen falta 2), y a la derecha el aviso más importante o la cantidad
// máxima viable.
void sampling_detail(const SamplingSession &s, char *line)
{
    const SessionMetrics &m = s.metrics();
    char left[16], right[16];
    if (m.summary.m >= 2)
        snprintf(left, sizeof(left), "CV %.1f%%", m.summary.cv * 100.0);
    else
        snprintf(left, sizeof(left), "CV --");

    if (s.first_inconsistent())
        snprintf(right, sizeof(right), "Repetir 1as");
    else if (s.pieces_missing() > 0)
        snprintf(right, sizeof(right), "Faltan %u", static_cast<unsigned>(s.pieces_missing()));
    else if (m.over_capacity)
        snprintf(right, sizeof(right), "Obj>cap");
    else if (m.light_pieces)
        snprintf(right, sizeof(right), "Liviana");
    else
        snprintf(right, sizeof(right), "Max %ld", static_cast<long>(m.max_viable));
    menu_format_left_right(line, MENU_LINE_LEN, PAGE_WIDTH, left, right);
}

void sampled_detail(const SamplingSession &s, char *line)
{
    const SessionMetrics &m = s.metrics();
    char left[16], right[16];
    snprintf(left, sizeof(left), "n=%u CV %.1f%%", static_cast<unsigned>(m.summary.m), m.summary.cv * 100.0);
    if (m.over_capacity)
        snprintf(right, sizeof(right), "Obj>cap");
    else if (m.light_pieces)
        snprintf(right, sizeof(right), "Liviana");
    else
        snprintf(right, sizeof(right), "Max %ld", static_cast<long>(m.max_viable));
    menu_format_left_right(line, MENU_LINE_LEN, PAGE_WIDTH, left, right);
}

void verdict_text(const weigh::PackResult &r, char *status)
{
    switch (r.verdict)
    {
    case Verdict::CONFORME:
        page_line(status, "CONFORME");
        break;
    case Verdict::FALTAN:
        page_line(status, "FALTAN %ld", static_cast<long>(r.correction));
        break;
    case Verdict::SOBRAN:
        page_line(status, "SOBRAN %ld", static_cast<long>(-r.correction));
        break;
    case Verdict::DUDOSO:
        // La cantidad es la del objetivo pero se supera un riesgo: la certeza
        // (P(k̂ | W)) dice cuánto fiarse.
        page_line(status, "Certeza %.1f%%", page_percent(r.p_k_hat));
        break;
    default:
        page_line(status, "NO VALIDO");
        break;
    }
}

void verify_status(const PackCounter &p, char *status)
{
    const uint16_t every = p.verify_every_now();
    if (every == 0)
        page_line(status, "Sin verif");
    else if (p.boost_left() > 0)
        page_line(status, "Verif 1/%u !", static_cast<unsigned>(every));
    else
        page_line(status, "Verif 1/%u", static_cast<unsigned>(every));
}
} // namespace

void count_page_format(const SamplingSession &s, const PackCounter &p, const CountPageData &data,
                       const char *const *labels, unsigned count, int selected, MenuView *view)
{
    page_begin(view);
    char status[MENU_LINE_LEN] = "";
    char *detail = view->lines[2];

    const char *title = "CONTEO";
    switch (count_stage(s, p, data.lot_pending))
    {
    case CountStage::NO_SAMPLE:
        page_line(status, "Obj %ld", static_cast<long>(s.config().target));
        page_big(view, "----", "pz");
        page_line(detail, "Sin muestra");
        break;

    case CountStage::SAMPLING:
        if (s.state() == SessionState::WAIT_ZERO)
        {
            page_line(status, "Vacie bandeja");
            page_line(detail, "Esperando el cero");
        }
        else
        {
            if (s.metrics().summary.m >= 2)
                certainty(s, status);
            else
                page_line(status, "MUESTREO");
            sampling_detail(s, detail);
        }
        number(view, s.pieces(), "pz");
        break;

    case CountStage::QUESTION:
        page_line(status, "%s %.2f g", s.pending_kind() == SampleEvent::SUSPECT_DOUBLE ? "Doble?" : "Rango?",
                 static_cast<double>(s.pending_weight()));
        number(view, s.pieces(), "pz");
        page_line(detail, "Descartar o contar");
        break;

    case CountStage::SAMPLED:
        certainty(s, status);
        number(view, s.config().target, "pz");
        sampled_detail(s, detail);
        break;

    case CountStage::BAG:
    {
        page_line(status, "Ponga bolsa");
        char grams[12];
        menu_format_grams(grams, sizeof(grams), data.net_mg);
        page_big(view, grams, "g");
        break;
    }

    case CountStage::WAIT_PACKAGE:
    {
        verify_status(p, status);
        number(view, p.stats().packages, "paq");
        const weigh::PackStats &st = p.stats();
        page_line(detail, "C%u F%u S%u D%u", static_cast<unsigned>(st.conform),
                 static_cast<unsigned>(st.missing), static_cast<unsigned>(st.extra),
                 static_cast<unsigned>(st.doubtful + st.invalid));
        break;
    }

    case CountStage::PACKAGE:
    {
        const weigh::Weighing &w = p.last();
        verdict_text(w.result, status);
        if (w.result.verdict == Verdict::INVALIDO)
            page_big(view, "----", "pz");
        else
            number(view, w.result.k_hat, "pz");
        char left[16], right[16];
        if (w.attempt > 1)
            snprintf(left, sizeof(left), "Paq %u/%u", static_cast<unsigned>(w.package),
                     static_cast<unsigned>(w.attempt));
        else
            snprintf(left, sizeof(left), "Paq %u", static_cast<unsigned>(w.package));
        snprintf(right, sizeof(right), "%.1f g", static_cast<double>(w.net_g));
        menu_format_left_right(detail, MENU_LINE_LEN, PAGE_WIDTH, left, right);
        break;
    }

    case CountStage::VERIFY:
        page_line(status, "VERIFICAR p.%u", static_cast<unsigned>(p.package()));
        if (strlen(status) > PAGE_WIDTH - 7) // "CONTEO " delante
            page_line(status, "VERIF p.%u", static_cast<unsigned>(p.package()));
        number(view, data.entry, "pz", data.editing);
        page_line(detail, "Cuente a mano");
        break;

    case CountStage::LOT:
    {
        // "GUARDAR LOTE"; con aviso, "GUARDAR" y el aviso (no caben juntos).
        if (data.lot_repeated)
            page_line(status, "Repetido");
        else if (data.lot_no_clock)
            page_line(status, "Sin hora");
        title = status[0] ? "GUARDAR" : "GUARDAR LOTE";
        char text[8];
        snprintf(text, sizeof(text), "%04u", static_cast<unsigned>(data.lot));
        page_big(view, text, "", data.editing); // el título ya dice LOTE
        char line[32];
        const unsigned n = data.lot_packages;
        const double g = static_cast<double>(data.lot_mean_g);
        snprintf(line, sizeof(line), "%u paq prom %.2f g", n, g);
        if (strlen(line) > PAGE_WIDTH)
            snprintf(line, sizeof(line), "%u paq prom %.1f g", n, g);
        if (strlen(line) > PAGE_WIDTH)
            snprintf(line, sizeof(line), "%u paq %.1f g", n, g);
        page_line(detail, "%s", line);
        break;
    }
    }

    page_title(view, title, status);
    page_actions(view, labels, count, selected);
}

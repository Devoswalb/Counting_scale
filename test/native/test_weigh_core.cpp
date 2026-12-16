// Pruebas del núcleo de cálculo de la balanza (src/lib/weigh_core): detección
// de lectura estable, muestreo pieza a pieza, estadística y modelo de conteo.
// No depende de Arduino ni del resto del firmware.
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "drivers/hx711/hx711_protocol.h"
#include "lib/weigh_core/bulk.h"
#include "lib/weigh_core/calibration.h"
#include "lib/weigh_core/count_model.h"
#include "lib/weigh_core/packer.h"
#include "modules/ui/bulk_page.h"
#include "modules/ui/count_page.h"
#include "modules/ui/page_format.h"
#include <vector>
#include "lib/weigh_core/sample_stats.h"
#include "lib/weigh_core/sampler.h"
#include "lib/weigh_core/session.h"
#include "lib/weigh_core/stability.h"
#include <string.h>

using namespace weigh;

static unsigned checks = 0;
static unsigned failures = 0;

static void check(bool condition, const char *description)
{
    ++checks;
    if (!condition)
    {
        ++failures;
        printf("FAIL: %s\n", description);
    }
}

static bool near(double a, double b, double tol)
{
    return fabs(a - b) <= tol;
}

// Generador determinista (xorshift32) y normal por Box-Muller.
static uint32_t rng_state = 2463534242u;
static void rng_seed(uint32_t seed) { rng_state = seed ? seed : 1u; }
static double uniform01()
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return (rng_state + 0.5) / 4294967296.0;
}
static double gaussian(double mean, double sd)
{
    const double u1 = uniform01(), u2 = uniform01();
    return mean + sd * sqrt(-2.0 * log(u1)) * cos(6.283185307179586 * u2);
}

// Resumen a mano: media, σ̂ y m dados.
static SampleSummary make_summary(double mean, double sd, uint16_t m)
{
    SampleSummary s;
    s.m = m;
    s.mean_g = mean;
    s.sd_g = sd;
    s.cv = sd / mean;
    s.sd_sup_g = sigma_upper(sd, m, 0.95);
    return s;
}

// --- Estadística ------------------------------------------------------------

static void test_normal()
{
    check(near(normal_quantile(0.975), 1.959964, 1e-6), "cuantil normal 97,5 %");
    check(near(normal_quantile(0.05), -1.644854, 1e-6), "cuantil normal 5 %");
    check(near(normal_quantile(1e-6), -4.753424, 1e-5), "cuantil normal en la cola");
    check(near(normal_cdf(1.959964), 0.975, 1e-6) && near(normal_cdf(0.0), 0.5, 1e-12), "función de distribución");
}

static void test_sigma_upper()
{
    // Valores de referencia de docs/estrategia.md, sección 3.6.
    check(near(sigma_upper(1.0, 20, 0.95), 1.37, 0.01), "σ_sup con 20 piezas: 1,37 σ̂");
    check(near(sigma_upper(1.0, 60, 0.95), 1.18, 0.01), "σ_sup con 60 piezas: 1,18 σ̂");
    check(near(sigma_upper(1.0, 100, 0.95), 1.13, 0.01), "σ_sup con 100 piezas: 1,13 σ̂");
    check(sigma_upper(1.0, 1, 0.95) == 0.0 && sigma_upper(0.0, 50, 0.95) == 0.0, "sin datos suficientes: 0");
    check(sigma_upper(1.0, 40, 0.99) > sigma_upper(1.0, 40, 0.95), "más confianza, cota mayor");
}

static void test_sample_stats()
{
    SampleStats st;
    check(st.summary().m == 0 && st.median() == 0.0, "muestra vacía");
    st.add(9.0f);
    st.add(11.0f);
    st.add(10.0f);
    SampleSummary s = st.summary();
    check(s.m == 3 && near(s.mean_g, 10.0, 1e-9) && near(s.sd_g, 1.0, 1e-9), "media y desviación");
    check(near(s.median_g, 10.0, 1e-9) && near(s.min_g, 9.0, 1e-9) && near(s.max_g, 11.0, 1e-9),
          "mediana, mínimo y máximo");
    check(near(s.cv, 0.1, 1e-9) && s.sd_sup_g > s.sd_g, "CV y cota superior");
    check(st.remove_last() && st.count() == 2 && near(st.summary().mean_g, 10.0, 1e-9) &&
              near(st.median(), 10.0, 1e-9),
          "deshacer la última pieza");
    st.clear();
    check(!st.remove_last() && st.count() == 0, "vaciar");
    for (uint16_t i = 0; i < SampleStats::CAPACITY; i++)
        st.add(10.0f);
    check(!st.add(10.0f) && st.count() == SampleStats::CAPACITY, "capacidad máxima");
}

// --- Modelo de conteo ---------------------------------------------------------

static void test_evaluate()
{
    const Risks risks; // 1/1000 corto, 5 % regalo
    const CountModel model(make_summary(10.0, 0.2, 60), ModelConfig());
    check(model.valid() && model.k_max() == 200, "modelo válido; k_max = 2000 / 10");

    PackResult r = model.evaluate(300.0, 30, risks);
    check(r.verdict == Verdict::CONFORME && r.k_hat == 30 && r.correction == 0, "300 g para 30: conforme");
    check(r.p_short <= risks.short_max && r.p_over <= risks.over_max && r.p_k_hat > 0.99, "certeza alta en el centro");

    r = model.evaluate(290.0, 30, risks);
    check(r.verdict == Verdict::FALTAN && r.k_hat == 29 && r.correction == 1, "290 g: falta 1");
    r = model.evaluate(320.0, 30, risks);
    check(r.verdict == Verdict::SOBRAN && r.k_hat == 32 && r.correction == -2, "320 g: sobran 2");

    r = model.evaluate(295.5, 30, risks);
    check(r.verdict != Verdict::CONFORME, "entre 29 y 30: nunca conforme");
    check(r.p_short + r.p_over <= 1.0 + 1e-12, "probabilidades coherentes");

    check(model.evaluate(0.0, 30, risks).verdict == Verdict::INVALIDO, "peso nulo: inválido");
    check(model.evaluate(2100.0, 30, risks).verdict == Verdict::INVALIDO, "más de la capacidad: inválido");
    check(model.evaluate(300.0, 0, risks).verdict == Verdict::INVALIDO, "objetivo 0: inválido");
    check(!CountModel(make_summary(10.0, 0.2, 1), ModelConfig()).valid(), "una sola pieza: sin modelo");

    // La tara de la bolsa reduce la capacidad útil.
    ModelConfig bag;
    bag.bag_tare_g = 500.0;
    check(CountModel(make_summary(10.0, 0.2, 60), bag).k_max() == 150, "bolsa de 500 g: k_max = 150");
}

static void test_conform_probability()
{
    const Risks risks;
    const ModelConfig cfg;
    const CountModel cv1(make_summary(10.0, 0.1, 60), cfg);
    check(cv1.conform_probability(20, risks) > 0.999, "CV 1 %, 20 piezas: casi siempre conforme");

    const CountModel cv2(make_summary(10.0, 0.2, 60), cfg);
    const double p20 = cv2.conform_probability(20, risks);
    const double p30 = cv2.conform_probability(30, risks);
    const double p50 = cv2.conform_probability(50, risks);
    check(p20 > p30 && p30 > p50, "paquete mayor, menos certeza");

    const double m20 = CountModel(make_summary(10.0, 0.2, 20), cfg).conform_probability(30, risks);
    const double m150 = CountModel(make_summary(10.0, 0.2, 150), cfg).conform_probability(30, risks);
    check(m20 < p30 && p30 < m150, "muestra mayor, más certeza");

    const double cv3 = CountModel(make_summary(10.0, 0.3, 60), cfg).conform_probability(30, risks);
    check(cv3 < p30, "CV mayor, menos certeza");

    ModelConfig bags = cfg;
    bags.sd_bag_g = 1.0;
    check(CountModel(make_summary(10.0, 0.2, 60), bags).conform_probability(30, risks) < p30,
          "bolsas variables, menos certeza");

    Risks strict = risks;
    strict.short_max = 1e-5;
    check(cv2.conform_probability(30, strict) < p30, "riesgo más exigente, menos certeza");

    check(cv2.conform_probability(0, risks) == 0.0 && cv2.conform_probability(201, risks) == 0.0,
          "objetivo fuera de rango: 0");

    const int32_t best = cv2.max_viable(risks, 0.95);
    check(best > 1 && cv2.conform_probability(best, risks) >= 0.95 &&
              cv2.conform_probability(best + 1, risks) < 0.95,
          "cantidad máxima viable");
}

// Simulación: paquetes de 28 a 32 piezas reales con una muestra de 40. De los
// aceptados como conformes, la proporción de cortos no debe superar riesgo_corto.
static void test_monte_carlo()
{
    rng_seed(12345);
    const double mu = 10.0, sigma = 0.25; // CV 2,5 %
    SampleStats st;
    for (int i = 0; i < 40; i++)
        st.add(static_cast<float>(gaussian(mu, sigma)));
    const CountModel model(st.summary(), ModelConfig());
    const Risks risks;
    const int32_t target = 30;

    unsigned accepted = 0, short_accepted = 0, over_accepted = 0;
    for (int i = 0; i < 20000; i++)
    {
        const int k = 28 + static_cast<int>(uniform01() * 5.0);
        double w = gaussian(0.0, 0.05); // ruido de la balanza
        for (int j = 0; j < k; j++)
            w += gaussian(mu, sigma);
        if (model.evaluate(w, target, risks).verdict != Verdict::CONFORME)
            continue;
        accepted++;
        if (k < target)
            short_accepted++;
        else if (k > target)
            over_accepted++;
    }
    check(accepted > 1000, "simulación: se aceptan paquetes");
    check(short_accepted <= accepted * risks.short_max, "simulación: cortos aceptados dentro de riesgo_corto");
    check(over_accepted <= accepted * risks.over_max, "simulación: regalados dentro de riesgo_regalo");
}

// --- Lectura estable ---------------------------------------------------------

static uint32_t now_ms = 0;
static unsigned feed(StabilityDetector &det, double grams, double noise, uint32_t duration_ms, float *value)
{
    unsigned events = 0;
    for (uint32_t t = 0; t < duration_ms; t += 12) // ~80 muestras/s
    {
        now_ms += 12;
        if (det.add(now_ms, static_cast<float>(grams + gaussian(0.0, noise))))
        {
            events++;
            if (value)
                *value = det.stable_value();
        }
    }
    return events;
}

static void test_stability()
{
    rng_seed(7);
    StabilityDetector det;
    float value = -1.0f;
    check(feed(det, 0.0, 0.03, 1000, &value) == 1 && near(value, 0.0, 0.05), "plato vacío: una meseta en 0");
    check(det.is_stable(), "sigue estable");

    // Pieza puesta: oscilación que se amortigua y queda en 10 g.
    unsigned events = 0;
    for (int i = 0; i < 40; i++)
    {
        const double osc = 3.0 * exp(-i / 8.0) * ((i % 2) ? 1.0 : -1.0);
        events += feed(det, 10.0 + osc, 0.03, 12, nullptr);
    }
    events += feed(det, 10.0, 0.03, 800, &value);
    check(events == 1 && near(value, 10.0, 0.05), "pieza de 10 g: una meseta tras asentarse");

    // Deriva continua: nunca estable.
    det.reset();
    unsigned drift_events = 0;
    for (int i = 0; i < 200; i++)
    {
        now_ms += 12;
        drift_events += det.add(now_ms, static_cast<float>(i * 0.03)) ? 1 : 0; // 2,5 g/s
    }
    check(drift_events == 0 && !det.is_stable(), "deriva de 2,5 g/s: sin meseta");

    // Pocas muestras: no basta con que pase el tiempo.
    det.reset();
    det.add(now_ms += 200, 5.0f);
    det.add(now_ms += 200, 5.0f);
    check(!det.add(now_ms += 200, 5.0f), "3 muestras en 400 ms: no es estable");
}

// --- Muestreo ----------------------------------------------------------------

static void test_sampler()
{
    SampleStats st;
    Sampler s(&st);
    s.start(0.0f);
    check(s.on_stable(10.1f) == SampleEvent::PIECE_ACCEPTED, "1.ª pieza");
    check(s.on_stable(20.0f) == SampleEvent::PIECE_ACCEPTED, "2.ª pieza");
    check(s.on_stable(30.2f) == SampleEvent::PIECE_ACCEPTED && s.pieces() == 3, "3.ª pieza, coherente");
    check(s.on_stable(30.4f) == SampleEvent::NONE && s.pieces() == 3, "misma meseta: nada");

    check(s.on_stable(50.3f) == SampleEvent::SUSPECT_DOUBLE && s.pending() && near(s.pending_weight(), 20.1, 0.01),
          "salto doble: pregunta");
    check(s.on_stable(50.3f) == SampleEvent::PENDING_DECISION, "con pregunta pendiente se ignoran lecturas");
    check(s.resolve(Decision::DISCARD) && !s.pending() && s.pieces() == 3, "doble descartada");
    check(!s.resolve(Decision::ACCEPT), "sin pregunta pendiente");

    check(s.on_stable(60.2f) == SampleEvent::PIECE_ACCEPTED && s.pieces() == 4, "4.ª pieza");
    check(s.on_stable(50.3f) == SampleEvent::PIECE_REMOVED && s.pieces() == 3, "retirada de la última pieza");
    check(s.on_stable(53.3f) == SampleEvent::SUSPECT_RANGE, "salto de 3 g: fuera de rango");
    check(s.resolve(Decision::ACCEPT) && s.pieces() == 4, "aceptada por el operario");
    check(s.on_stable(45.0f) == SampleEvent::REMOVAL_UNMATCHED && s.pieces() == 4,
          "retirada que no coincide: aviso, la muestra no cambia");

    check(s.on_stable(-400.0f) == SampleEvent::TRAY_OFF, "bandeja retirada");
    check(s.on_stable(-400.2f) == SampleEvent::NONE, "sigue retirada");
    check(s.on_stable(0.3f) == SampleEvent::TRAY_EMPTIED, "vuelve vacía: nuevo cero");
    check(s.on_stable(10.2f) == SampleEvent::PIECE_ACCEPTED && s.pieces() == 5, "sigue contando tras vaciar");
    check(s.on_stable(0.1f) == SampleEvent::TRAY_EMPTIED, "vaciada sin retirar la bandeja");

    // Las primeras piezas sin referencia: una doble al principio se detecta al tercer salto.
    s.start(0.0f);
    s.on_stable(20.0f);
    s.on_stable(30.0f);
    check(s.on_stable(40.0f) == SampleEvent::FIRST_INCONSISTENT, "doble al empezar: primeras piezas incoherentes");
}

// Cadena completa: lecturas en bruto → detector → muestreo → modelo.
static void test_end_to_end()
{
    rng_seed(99);
    StabilityDetector det;
    SampleStats st;
    Sampler s(&st);
    float value = 0.0f;
    feed(det, 0.0, 0.03, 600, &value);
    s.start(value);

    double load = 0.0, sum = 0.0;
    unsigned accepted = 0;
    for (int i = 0; i < 25; i++)
    {
        const double piece = gaussian(12.0, 0.3);
        sum += piece;
        load += piece;
        // Mano encima: lectura inestable, luego la pieza asentada.
        for (int j = 0; j < 20; j++)
            feed(det, load + 4.0 * ((j % 2) ? 1.0 : -1.0), 0.03, 12, nullptr);
        if (feed(det, load, 0.03, 600, &value) == 1 && s.on_stable(value) == SampleEvent::PIECE_ACCEPTED)
            accepted++;
    }
    const SampleSummary sum_st = st.summary();
    check(accepted == 25 && sum_st.m == 25, "25 piezas puestas, 25 contadas");
    check(near(sum_st.mean_g, sum / 25.0, 0.02), "media de la muestra igual a la real");
    const CountModel model(sum_st, ModelConfig());
    // CV ≈ 2,5 % con 25 piezas: paquetes de 10 casi siempre conformes, de 50 nunca.
    check(model.valid() && model.conform_probability(10, Risks()) > 0.99 &&
              model.conform_probability(50, Risks()) < 0.01,
          "modelo listo tras el muestreo");
}

// --- Sesión de muestreo --------------------------------------------------------

// Pone n piezas de una en una sobre `load` (lecturas estables acumuladas).
static void place(SamplingSession &s, double &load, int n, double mean, double sd)
{
    for (int i = 0; i < n; i++)
    {
        load += gaussian(mean, sd);
        s.on_stable(static_cast<float>(load));
    }
}

static void test_session()
{
    rng_seed(4242);
    SamplingSession s;
    check(s.state() == SessionState::IDLE && s.finish() == FinishResult::NOT_ACTIVE, "sin muestreo: IDLE");

    s.start(false, 0.0f);
    check(s.state() == SessionState::WAIT_ZERO, "sin lectura estable: espera el cero");
    s.on_stable(0.02f);
    check(s.state() == SessionState::ACTIVE && s.pieces() == 0, "primera meseta: cero de la bandeja");

    double load = 0.02;
    place(s, load, 19, 12.0, 0.3);
    check(s.pieces() == 19 && s.pieces_missing() == 1, "19 piezas: falta 1");
    check(s.finish() == FinishResult::TOO_FEW && s.state() == SessionState::ACTIVE, "con 19 no se puede terminar");
    check(s.metrics().model_valid && s.metrics().summary.m == 19, "métricas al día pieza a pieza");

    // Pieza doble: pregunta pendiente, no se puede terminar hasta responder.
    load += 24.0;
    check(s.on_stable(static_cast<float>(load)) == SampleEvent::SUSPECT_DOUBLE && s.state() == SessionState::PENDING,
          "doble: pregunta pendiente");
    check(s.pending_kind() == SampleEvent::SUSPECT_DOUBLE, "tipo de pregunta");
    check(s.finish() == FinishResult::PENDING, "con pregunta pendiente no se termina");
    check(s.resolve(Decision::DISCARD) && s.state() == SessionState::ACTIVE && s.pieces() == 19, "doble descartada");

    place(s, load, 21, 12.0, 0.3);
    check(s.pieces() == 40 && s.pieces_missing() == 0, "40 piezas");
    check(s.finish() == FinishResult::OK && s.state() == SessionState::DONE, "terminado");
    const SessionMetrics m = s.metrics();
    check(m.model_valid && near(m.summary.mean_g, 12.0, 0.2) && m.certainty > 0.0 && m.max_viable > 0,
          "resultado: media, certeza y máximo viable");
    check(!m.over_capacity && !m.light_pieces, "sin avisos");
    check(s.on_stable(static_cast<float>(load + 12.0)) == SampleEvent::NONE && s.pieces() == 40,
          "terminado: las lecturas ya no cuentan");

    // Cambiar el objetivo recalcula sin repetir la muestra.
    s.set_target(10);
    check(s.metrics().certainty > m.certainty, "objetivo menor: más certeza, misma muestra");
    s.set_target(200);
    check(s.metrics().over_capacity, "200 × 12 g supera 2000 g");
    s.set_target(30);

    Risks strict;
    strict.short_max = 1e-6;
    s.set_risks(strict);
    check(s.metrics().certainty < m.certainty, "riesgo más exigente: menos certeza");

    s.cancel();
    check(s.state() == SessionState::IDLE && s.pieces() == 0, "cancelar: sin muestra");

    // Piezas ligeras y primeras piezas incoherentes.
    s.start(true, 0.0f);
    load = 0.0;
    place(s, load, 5, 5.0, 0.1);
    check(s.metrics().light_pieces, "piezas de 5 g: aviso de peso mínimo");
    s.start(true, 0.0f);
    s.on_stable(20.0f);
    s.on_stable(30.0f);
    s.on_stable(40.0f);
    check(s.first_inconsistent(), "doble al empezar: aviso");
    s.start(true, 0.0f);
    check(!s.first_inconsistent() && s.pieces() == 0, "un muestreo nuevo borra el aviso y la muestra");
}

// Líneas de la vista dentro de las 20 columnas.
static bool view_fits(const MenuView &v)
{
    for (int i = 0; i < MENU_MAX_VISIBLE; i++)
        if (strlen(v.lines[i]) > PAGE_WIDTH)
            return false;
    return true;
}

static const char *const COUNT_LABELS[] = {"Terminar", "Cancelar"};

static void count_view(const SamplingSession &s, const PackCounter &p, const CountPageData &d, MenuView *v)
{
    count_page_format(s, p, d, COUNT_LABELS, 2, -1, v);
}

// Página CONTEO, fase de muestreo.
static void test_count_page_sampling()
{
    rng_seed(77);
    MenuView v;
    CountPageData d = {};
    SamplingSession s;
    PackCounter idle;

    count_view(s, idle, d, &v);
    check(count_stage(s, idle) == CountStage::NO_SAMPLE && strcmp(v.lines[0], "CONTEO        Obj 30") == 0 &&
              strcmp(v.big, "----") == 0 && strcmp(v.lines[2], "Sin muestra") == 0,
          "conteo: sin muestra");

    s.start(false, 0.0f);
    count_view(s, idle, d, &v);
    check(count_stage(s, idle) == CountStage::SAMPLING && strcmp(v.lines[0], "CONTEO Vacie bandeja") == 0 &&
              strcmp(v.lines[2], "Esperando el cero") == 0,
          "conteo: muestreo esperando el cero");

    s.on_stable(0.0f);
    s.on_stable(12.0f);
    count_view(s, idle, d, &v);
    check(strstr(v.lines[0], "MUESTREO") != nullptr && strcmp(v.big, "1") == 0 &&
              strcmp(v.lines[2], "CV --      Faltan 19") == 0,
          "conteo: muestreo con una pieza (sin CV todavía)");

    double load = 12.0;
    place(s, load, 29, 12.0, 0.3);
    count_view(s, idle, d, &v);
    check(strstr(v.lines[0], "Certeza ") != nullptr && strcmp(v.big, "30") == 0 &&
              strncmp(v.lines[2], "CV ", 3) == 0 && strstr(v.lines[2], "%") != nullptr &&
              strstr(v.lines[2], "Max ") != nullptr && view_fits(v),
          "conteo: 30 piezas, certeza, CV y máximo viable");

    load += 24.0;
    s.on_stable(static_cast<float>(load));
    count_view(s, idle, d, &v);
    check(count_stage(s, idle) == CountStage::QUESTION && strstr(v.lines[0], "Doble? 24.00 g") != nullptr &&
              strcmp(v.lines[2], "Descartar o contar") == 0 && view_fits(v),
          "conteo: pregunta de pieza doble");
    s.resolve(Decision::DISCARD);

    s.finish();
    count_view(s, idle, d, &v);
    check(count_stage(s, idle) == CountStage::SAMPLED && strstr(v.lines[0], "Certeza ") != nullptr &&
              strcmp(v.big, "30") == 0 && strncmp(v.lines[2], "n=30 CV ", 8) == 0,
          "conteo: muestreo terminado, objetivo en grande");

    s.set_target(200);
    count_view(s, idle, d, &v);
    check(strcmp(v.big, "200") == 0 && strstr(v.lines[2], "Obj>cap") != nullptr, "conteo: aviso de capacidad");

    // Valores extremos: siguen cabiendo en 20 caracteres.
    s.set_target(2000);
    s.start(true, 0.0f);
    load = 0.0;
    place(s, load, 500, 12.0, 0.3);
    count_view(s, idle, d, &v);
    check(strcmp(v.big, "500") == 0 && view_fits(v), "conteo: 500 piezas y objetivo 2000 caben");
}

// --- Márgenes configurables del muestreo -----------------------------------------

static void test_sampler_margins()
{
    SampleStats st;
    Sampler s(&st);
    s.start(0.0f);
    s.on_stable(10.0f);
    s.on_stable(20.0f);
    s.on_stable(30.0f);
    check(s.on_stable(44.0f) == SampleEvent::PIECE_ACCEPTED, "14 g con mediana 10 y márgenes de fábrica: pieza");
    s.on_stable(30.0f); // retirada

    SamplerConfig c = s.config();
    c.single_hi = 1.2f;
    s.set_config(c);
    check(s.pieces() == 3, "cambiar los márgenes conserva la muestra");
    check(s.on_stable(44.0f) == SampleEvent::SUSPECT_DOUBLE, "HIGH 120 %: 14 g pregunta");
    s.resolve(Decision::DISCARD);
    s.on_stable(30.0f);

    c.double_hi = 1.3f;
    s.set_config(c);
    check(s.on_stable(44.0f) == SampleEvent::SUSPECT_RANGE, "DOUBLE 130 %: 14 g fuera de rango");
    s.resolve(Decision::DISCARD);
    s.on_stable(30.0f);

    c.single_lo = 0.8f;
    s.set_config(c);
    check(s.on_stable(37.0f) == SampleEvent::SUSPECT_RANGE, "LOW 80 %: 7 g fuera de rango");
    s.resolve(Decision::DISCARD);

    // A través de la sesión.
    SamplingSession ses;
    ses.start(true, 0.0f);
    ses.on_stable(10.0f);
    ses.on_stable(20.0f);
    ses.on_stable(30.0f);
    SamplerConfig sc = ses.config().sampler;
    sc.single_hi = 1.2f;
    ses.set_sampler_config(sc);
    check(ses.pieces() == 3 && ses.on_stable(44.0f) == SampleEvent::SUSPECT_DOUBLE &&
              ses.state() == SessionState::PENDING,
          "sesión: márgenes nuevos sin perder la muestra");
}

// --- Protocolo del HX711 ---------------------------------------------------------

// HX711 simulado: presenta el bit siguiente en cada flanco de subida de SCK
// y, tras los 24 bits, sube DOUT hasta la conversión siguiente (como el real).
static struct
{
    uint32_t word;
    int pulses;
    bool sck;
    bool dout;
} fake;

static void fake_sck(bool high)
{
    if (high && !fake.sck)
    {
        const int bit = 23 - fake.pulses;
        fake.dout = bit < 0 || ((fake.word >> bit) & 1u);
        fake.pulses++;
    }
    fake.sck = high;
}

static bool fake_dout() { return fake.dout; }

// Cableado roto: DOUT unido a SCK (lee lo mismo que se escribe en SCK).
static bool shorted_sck = false;
static void shorted_set_sck(bool high) { shorted_sck = high; }
static bool shorted_dout() { return shorted_sck; }

static int32_t fake_read(uint32_t word, Hx711Gain gain)
{
    fake.word = word;
    fake.pulses = 0;
    fake.sck = false;
    const Hx711Io io = {fake_sck, fake_dout, nullptr};
    return hx711_shift_in(io, gain);
}

static void test_hx711_protocol()
{
    check(hx711_sign_extend(0x000001) == 1 && hx711_sign_extend(0xFFFFFF) == -1, "complemento a dos de 24 bits");
    check(hx711_sign_extend(0x800000) == HX711_MIN && hx711_sign_extend(0x7FFFFF) == HX711_MAX, "extremos");
    check(fake_read(0x123456, Hx711Gain::A128) == 0x123456 && fake.pulses == 25 && !fake.sck,
          "lectura canal A 128: 25 pulsos, SCK termina en bajo");
    check(fake_read(0xFEDCBA, Hx711Gain::B32) == static_cast<int32_t>(0xFFFEDCBA) && fake.pulses == 26,
          "negativo y canal B: 26 pulsos");
    check(fake_read(0x000000, Hx711Gain::A64) == 0 && fake.pulses == 27, "canal A 64: 27 pulsos");
    check(hx711_saturated(fake_read(0x7FFFFF, Hx711Gain::A128)) && hx711_saturated(fake_read(0x800000, Hx711Gain::A128)),
          "saturación arriba y abajo");
    check(!hx711_saturated(fake_read(0x7FFFFE, Hx711Gain::A128)), "justo debajo del máximo: válido");

    // Lectura comprobada: un HX711 deja DOUT en alto al terminar.
    fake.word = 0x000010;
    fake.pulses = 0;
    fake.sck = false;
    int32_t v = 0;
    const Hx711Io io = {fake_sck, fake_dout, nullptr};
    check(hx711_read_checked(io, Hx711Gain::A128, &v) && v == 0x10, "HX711 que responde: lectura válida");

    // DOUT unido a SCK: en reposo parece "listo" y cada bit sale en 1 (-1).
    const Hx711Io shorted = {shorted_set_sck, shorted_dout, nullptr};
    check(!hx711_read_checked(shorted, Hx711Gain::A128, &v) && v == -1,
          "DOUT unido a SCK: lectura -1 rechazada (DOUT no sube al terminar)");
}

// --- Calibración -----------------------------------------------------------------

static void test_calibration()
{
    // Célula real: 1100 cuentas/g, bandeja vacía en 50 000 cuentas.
    const float TRUE_F = 1100.0f, TRUE_ZERO = 50000.0f;
    auto counts = [&](float g, float sign) { return static_cast<int32_t>(TRUE_ZERO + sign * g * TRUE_F); };

    ScaleCalibration cal; // por defecto: 1000 cuentas/g, cero 0
    const float tare = cal_grams(cal, counts(0, 1));
    check(near(tare, 50.0, 1e-3), "sin calibrar: la bandeja vacía lee 50 g");
    const float net = cal_grams(cal, counts(500, 1)) - tare;
    check(cal_update(&cal, tare, net, 500.0f, 2000.0f) == CalResult::OK, "calibración con 500 g");
    check(near(cal.counts_per_g, TRUE_F, 0.01) && near(cal.zero_counts, TRUE_ZERO, 0.5), "factor y cero");
    check(near(cal_grams(cal, counts(500, 1)), 500.0, 1e-3) && near(cal_grams(cal, counts(12.5f, 1)), 12.5, 1e-3) &&
              near(cal_grams(cal, counts(0, 1)), 0.0, 1e-3),
          "tras calibrar lee 0, 12,5 y 500 g");

    ScaleCalibration inv;
    const float tare_i = cal_grams(inv, counts(0, -1));
    const float net_i = cal_grams(inv, counts(1000, -1)) - tare_i;
    check(cal_update(&inv, tare_i, net_i, 1000.0f, 2000.0f) == CalResult::OK && inv.counts_per_g < 0 &&
              near(cal_grams(inv, counts(250, -1)), 250.0, 1e-3),
          "célula al revés: factor negativo, lectura correcta");

    ScaleCalibration bad;
    check(cal_update(&bad, 0, 30, 30.0f, 2000.0f) == CalResult::MASS_OUT_OF_RANGE, "masa de 30 g: demasiado poca");
    check(cal_update(&bad, 0, 2500, 2500.0f, 2000.0f) == CalResult::MASS_OUT_OF_RANGE, "masa por encima de la capacidad");
    check(cal_update(&bad, 0, 5, 500.0f, 2000.0f) == CalResult::TOO_LITTLE, "lectura casi sin cambio: ¿sin masa?");
    bad.counts_per_g = 40000.0f;
    check(cal_update(&bad, 0, 2000, 500.0f, 2000.0f) == CalResult::FACTOR_OUT_OF_RANGE && bad.counts_per_g == 40000.0f,
          "factor absurdo: rechazado y sin cambios");

    check(cal_power_on_zero_ok(false, 900.0f, 200.0f), "sin calibrar: cero al encender siempre");
    check(cal_power_on_zero_ok(true, -150.0f, 200.0f) && !cal_power_on_zero_ok(true, 250.0f, 200.0f),
          "calibrada: cero al encender solo cerca del cero");
}

static void test_stability_rates()
{
    const StabilityConfig fast = stability_for_rate(80.0f);
    check(fast.window_ms == 300 && fast.min_samples == 8, "80/s: 300 ms y 8 muestras");
    const StabilityConfig slow = stability_for_rate(10.0f);
    check(slow.window_ms == 360 && slow.min_samples == 5, "10/s: 360 ms y 5 muestras");
    check(stability_for_rate(1.0f).window_ms == 720, "ritmo absurdo: se limita a 5/s");

    // A 10/s con retraso irregular del bucle: estable a la 5.ª-6.ª muestra.
    StabilityDetector d(slow), d_default;
    int became = -1, became_default = -1;
    for (int i = 0; i < 12; i++)
    {
        const uint32_t t = 1000 + i * 100 + (i % 3) * 7;
        const float g = 12.0f + ((i % 2) ? 0.05f : -0.05f);
        if (d.add(t, g) && became < 0)
            became = i;
        if (d_default.add(t, g) && became_default < 0)
            became_default = i;
    }
    check(became >= 4 && became <= 5, "10/s con su ajuste: estable en ~0,5 s");
    check(became_default < 0, "10/s con el ajuste de 80/s: nunca estable (por eso se mide el ritmo)");
}

// --- Conteo de paquetes ----------------------------------------------------------

static std::vector<Weighing> sunk;
static void sink_weighing(const Weighing &w, void *) { sunk.push_back(w); }

// Muestreo terminado de 40 piezas de 12 g (CV ~1,7 %), objetivo 30.
static void finished_session(SamplingSession &s)
{
    rng_seed(2024);
    s.start(true, 0.0f);
    double load = 0.0;
    place(s, load, 40, 12.0, 0.2);
    s.finish();
}

static void test_packer()
{
    SamplingSession s;
    PackCounter p;
    sunk.clear();
    p.set_sink(sink_weighing, nullptr);
    VerifyConfig never;
    never.every = 0;
    p.set_verify(never);

    check(!p.start(nullptr) && !p.start(&s), "sin muestreo terminado no se cuenta");
    finished_session(s);
    check(s.state() == SessionState::DONE && p.start(&s) && p.state() == PackState::WAIT_BAG, "empieza esperando la bolsa");
    check(p.on_stable(360.0f, 0) == PackEvent::NONE, "sin tarar la bolsa no se evalúa");
    p.bag_tared();
    check(p.state() == PackState::EMPTY && p.on_stable(0.2f, 0) == PackEvent::NONE, "bolsa tarada, bandeja vacía");

    // Paquete 1: conforme a la primera.
    check(p.on_stable(360.1f, 450) == PackEvent::WEIGHED && p.state() == PackState::LOADED, "paquete 1 pesado");
    check(p.last().package == 1 && p.last().attempt == 1 && p.last().result.verdict == Verdict::CONFORME &&
              p.last().result.k_hat == 30 && p.last().settle_ms == 450,
          "30 piezas: CONFORME");
    check(p.on_stable(360.2f, 0) == PackEvent::NONE && sunk.empty(), "misma pesada; nada registrado todavía");
    check(p.on_stable(-1.5f, 0) == PackEvent::CLOSED && p.state() == PackState::EMPTY, "retirado: cerrado");
    check(sunk.size() == 1 && sunk[0].package == 1 && sunk[0].k_real == K_REAL_UNKNOWN, "pesada registrada al cerrar");

    // Paquete 2: faltan 2, se corrige encima de la balanza.
    p.on_stable(336.0f, 0);
    check(p.last().package == 2 && p.last().result.verdict == Verdict::FALTAN && p.last().result.correction == 2,
          "28 piezas: FALTAN 2");
    check(p.on_stable(359.9f, 0) == PackEvent::WEIGHED && p.last().attempt == 2 &&
              p.last().result.verdict == Verdict::CONFORME,
          "corregido: 2.ª pesada CONFORME");
    check(sunk.size() == 2 && sunk[1].attempt == 1 && sunk[1].result.verdict == Verdict::FALTAN,
          "la 1.ª pesada se registra al llegar la 2.ª");
    p.on_stable(0.0f, 0);

    // Paquete 3: sobra 1.
    p.on_stable(372.0f, 0);
    check(p.last().result.verdict == Verdict::SOBRAN && p.last().result.correction == -1, "31 piezas: SOBRAN 1");
    p.on_stable(0.0f, 0);
    check(p.stats().packages == 3 && p.stats().conform == 2 && p.stats().extra == 1 && p.stats().corrected == 1,
          "resumen: 3 paquetes, 2 conformes, 1 corregido");
    check(p.stats().weighed == 3 && p.stats().pieces == 91 && fabs(p.stats().weight_min_g - 359.9f) < 1e-3 &&
              fabs(p.stats().weight_max_g - 372.0f) < 1e-3 &&
              fabs(p.stats().weight_mean_g() - (360.1 + 359.9 + 372.0) / 3.0) < 1e-3,
          "lote: última pesada de cada paquete (piezas, peso medio, mín. y máx.)");

    // Verificación pedida, conteo que coincide.
    VerifyConfig always;
    always.every = 1;
    always.boost_every = 1;
    always.boost_span = 3;
    p.set_verify(always);
    p.on_stable(360.0f, 0);
    check(p.on_stable(0.0f, 0) == PackEvent::VERIFY_REQUEST && p.state() == PackState::VERIFY, "toca verificar");
    const size_t before = sunk.size();
    check(p.on_stable(360.0f, 0) == PackEvent::NONE && sunk.size() == before, "verificando: se ignoran lecturas");
    check(p.submit_k_real(30) == PackEvent::VERIFY_OK && p.state() == PackState::EMPTY, "conteo manual coincide");
    check(sunk.size() == before + 1 && sunk.back().k_real == 30, "la pesada se registra con k_real");
    check(p.submit_k_real(30) == PackEvent::NONE, "sin verificación pendiente");

    // Fallo: refuerzo durante 3 paquetes.
    p.on_stable(360.0f, 0);
    p.on_stable(0.0f, 0);
    check(p.submit_k_real(29) == PackEvent::VERIFY_MISMATCH && p.stats().mismatches == 1 && p.boost_left() == 3,
          "conteo distinto: fallo y refuerzo");
    check(p.stats().pieces == 91 + 30 + 29, "lote: piezas contadas a mano en los verificados");

    // Frecuencias al azar: 1 de cada 10, y 1 de cada 2 tras un fallo.
    VerifyConfig ten;
    ten.every = 10;
    ten.boost_every = 2;
    ten.boost_span = 400;
    p.set_verify(always);
    while (p.boost_left() > 0) // agotar el refuerzo anterior
    {
        p.on_stable(360.0f, 0);
        p.on_stable(0.0f, 0);
        p.submit_k_real(30);
    }
    p.set_verify(ten);
    p.seed(12345);
    while (p.boost_left() == 0) // provocar un fallo: empiezan 400 paquetes de refuerzo
    {
        p.on_stable(360.0f, 0);
        if (p.on_stable(0.0f, 0) == PackEvent::VERIFY_REQUEST)
            p.submit_k_real(29);
    }
    int asked = 0, asked_boost = 0;
    for (int i = 0; i < 2000; i++)
    {
        const bool boosted = p.boost_left() > 0;
        p.on_stable(360.0f, 0);
        if (p.on_stable(0.0f, 0) == PackEvent::VERIFY_REQUEST)
        {
            (boosted ? asked_boost : asked)++;
            p.submit_k_real(30);
        }
    }
    check(asked_boost > 150 && asked_boost < 250, "refuerzo: ~1 de cada 2 durante 400 paquetes");
    check(asked > 120 && asked < 200, "después: ~1 de cada 10");

    // Parar con un paquete encima entrega su pesada.
    p.set_verify(never);
    p.on_stable(348.0f, 0);
    const size_t n = sunk.size();
    p.stop();
    check(p.state() == PackState::IDLE && sunk.size() == n + 1, "parar con paquete: pesada registrada");

    // Un muestreo nuevo para el conteo.
    p.start(&s);
    p.bag_tared();
    s.start(true, 0.0f);
    check(p.on_stable(360.0f, 0) == PackEvent::SESSION_LOST && p.state() == PackState::IDLE,
          "muestreo nuevo: el conteo se para");
}

// Página CONTEO, fase de conteo de paquetes.
static void test_count_page_packing()
{
    MenuView v;
    CountPageData d = {};
    SamplingSession s;
    finished_session(s);
    PackCounter p;
    VerifyConfig cfg;
    p.set_verify(cfg);

    p.start(&s);
    count_view(s, p, d, &v);
    check(count_stage(s, p) == CountStage::BAG && strcmp(v.lines[0], "CONTEO   Ponga bolsa") == 0 &&
              strcmp(v.big, "0.00") == 0 && strcmp(v.big_unit, "g") == 0,
          "conteo: bolsa, peso en g");

    p.bag_tared();
    count_view(s, p, d, &v);
    check(count_stage(s, p) == CountStage::WAIT_PACKAGE && strcmp(v.lines[0], "CONTEO   Verif 1/100") == 0 &&
              strcmp(v.big, "0") == 0 && strcmp(v.big_unit, "paq") == 0 && strcmp(v.lines[2], "C0 F0 S0 D0") == 0,
          "conteo: sin paquete, paquetes cerrados y resumen");

    p.on_stable(360.0f, 0);
    count_view(s, p, d, &v);
    check(count_stage(s, p) == CountStage::PACKAGE && strcmp(v.lines[0], "CONTEO      CONFORME") == 0 &&
              strcmp(v.big, "30") == 0 && strncmp(v.lines[2], "Paq 1 ", 6) == 0 &&
              strstr(v.lines[2], "360.0 g") != nullptr,
          "conteo: paquete conforme");

    p.on_stable(336.0f, 0);
    count_view(s, p, d, &v);
    check(strstr(v.lines[0], "FALTAN 2") != nullptr && strncmp(v.lines[2], "Paq 1/2", 7) == 0,
          "conteo: faltan, segunda pesada");

    p.on_stable(2500.0f, 0);
    count_view(s, p, d, &v);
    check(strstr(v.lines[0], "NO VALIDO") != nullptr && strcmp(v.big, "----") == 0, "conteo: fuera de capacidad");

    VerifyConfig always;
    always.every = 1;
    p.set_verify(always);
    p.on_stable(0.0f, 0);
    d.entry = 31;
    d.editing = true;
    count_view(s, p, d, &v);
    check(count_stage(s, p) == CountStage::VERIFY && strcmp(v.lines[0], "CONTEO VERIFICAR p.1") == 0 &&
              strcmp(v.big, "31") == 0 && v.big_hl == 1 && view_fits(v),
          "conteo: verificación, piezas en negativo al editar");

    p.submit_k_real(29);
    d.editing = false;
    count_view(s, p, d, &v);
    check(strstr(v.lines[0], "Verif 1/5 !") != nullptr, "conteo: tras un fallo se ve el refuerzo");

    // Pregunta del lote: tiene prioridad sobre el resto.
    d.lot_pending = true;
    d.lot = 42;
    d.lot_packages = 42;
    d.lot_mean_g = 152.3f;
    count_view(s, p, d, &v);
    check(count_stage(s, p, true) == CountStage::LOT && strncmp(v.lines[0], "GUARDAR LOTE ", 13) == 0 &&
              strcmp(v.big, "0042") == 0 && v.big_unit[0] == 0 &&
              strcmp(v.lines[2], "42 paq prom 152.30 g") == 0 && view_fits(v),
          "lote: número de 4 cifras, paquetes y peso medio");
    d.lot_repeated = true;
    d.lot_no_clock = true;
    d.lot_packages = 1234;
    d.lot_mean_g = 1234.56f;
    d.editing = true;
    count_view(s, p, d, &v);
    check(strcmp(v.lines[0], "GUARDAR     Repetido") == 0 && v.big_hl == 1 && view_fits(v) &&
              strncmp(v.lines[2], "1234 paq", 8) == 0,
          "lote repetido, editando, detalle recortado");
    d.lot_repeated = false;
    count_view(s, p, d, &v);
    check(strcmp(v.lines[0], "GUARDAR     Sin hora") == 0, "lote sin hora");
}

static BulkConfig uniform_labels()
{
    BulkConfig c;
    c.cv = 0.01;
    c.sd_scale_g = 0.01;
    return c;
}

static void test_bulk()
{
    BulkCounter b;
    b.set_config(uniform_labels());
    check(b.state() == BulkState::IDLE && b.on_stable(6.0f) == BulkEvent::NONE, "granel parado: ignora lecturas");
    b.start();
    check(b.state() == BulkState::WAIT_ZERO && b.set_sample(30, 6.0) == SampleCheck::NOT_WAITING,
          "sin tarar no hay muestra");
    b.tared();
    check(b.state() == BulkState::WAIT_SAMPLE, "tarada: espera la muestra");
    check(b.set_sample(0, 6.0) == SampleCheck::BAD_COUNT, "muestra de 0 piezas: rechazada");
    check(b.set_sample(30, 0.25) == SampleCheck::TOO_LIGHT, "pieza por debajo del ruido: rechazada");
    check(b.set_sample(30, 6.0) == SampleCheck::OK && b.state() == BulkState::COUNTING && b.sample_pieces() == 30 &&
              near(b.piece_g(), 0.2, 1e-12),
          "muestra de 30 en 6 g: 0,2 g por pieza");
    check(near(b.variance(30), 30 * 4e-6 * 2 + 1e-4 * 2, 1e-12), "v(k) con la muestra en bloque");
    check(near(b.piece_rel_error(), sqrt(1e-4 / 30 + (0.01 / 6.0) * (0.01 / 6.0)), 1e-12), "error relativo de μ̂");
    const BulkEstimate &e0 = b.estimate();
    check(e0.valid && e0.k_hat == 30 && e0.margin == 0 && e0.p_k_hat > 0.999, "la muestra se cuenta exacta");

    const int32_t limit = b.enlarge_limit();
    check(limit >= 64 && limit <= 70, "pista de ampliación: unas 68 piezas");
    check(b.on_stable(12.0f) == BulkEvent::ENLARGED && b.sample_pieces() == 60 && b.enlargements() == 1,
          "60 piezas con P alta: la muestra crece");
    check(b.piece_rel_error() < sqrt(1e-4 / 30 + (0.01 / 6.0) * (0.01 / 6.0)), "la muestra ampliada da menos error");
    check(b.on_stable(18.0f) == BulkEvent::ENLARGED && b.sample_pieces() == 90, "y otra vez a 90");
    check(b.on_stable(19.1f) == BulkEvent::ESTIMATE && b.sample_pieces() == 90,
          "lectura entre dos cantidades: no amplía");
    check(b.on_stable(10.0f) == BulkEvent::ESTIMATE && b.estimate().k_hat == 50 && b.sample_pieces() == 90,
          "menos piezas que la muestra: solo estima");

    check(b.on_stable(1000.0f) == BulkEvent::ESTIMATE && b.sample_pieces() == 90, "montón grande: no amplía");
    const BulkEstimate &big = b.estimate();
    check(big.valid && big.k_hat == 5000 && big.margin >= 8 && big.margin <= 16 && big.p_k_hat < 0.2,
          "1000 g: unas 5000 piezas ± 12");
    check(b.enlarge_limit() <= 130, "la ampliación tiene un techo");

    check(b.on_stable(0.02f) == BulkEvent::EMPTY && !b.estimate().valid, "bandeja vacía");
    check(b.on_stable(2100.0f) == BulkEvent::ESTIMATE && !b.estimate().valid, "fuera de la capacidad");
    b.stop();
    check(b.state() == BulkState::IDLE, "detener");

    // Objetivo: aviso una sola vez al alcanzarlo con su margen.
    BulkConfig tc = uniform_labels();
    tc.target = 5000;
    BulkCounter t;
    t.set_config(tc);
    t.start();
    t.tared();
    t.set_sample(90, 18.0);
    check(t.on_stable(980.0f) == BulkEvent::ESTIMATE && t.target_status() == TargetStatus::BELOW, "por debajo del objetivo");
    check(t.on_stable(1000.0f) == BulkEvent::ESTIMATE && t.target_status() == TargetStatus::CLOSE,
          "justo el objetivo: el margen no lo asegura");
    check(t.on_stable(1004.0f) == BulkEvent::TARGET_REACHED && t.target_status() == TargetStatus::REACHED,
          "objetivo asegurado: aviso");
    check(t.on_stable(1004.4f) == BulkEvent::ESTIMATE, "el aviso no se repite");
    t.on_stable(980.0f);
    check(t.on_stable(1004.0f) == BulkEvent::TARGET_REACHED, "tras bajar del objetivo, se avisa otra vez");

    // Valores por defecto (CV 3 %, ruido 50 mg): la muestra de 30 no puede crecer.
    BulkCounter d;
    d.start();
    d.tared();
    d.set_sample(30, 6.0);
    check(d.enlarge_limit() == 30, "piezas poco uniformes: sin ampliación");
    check(d.on_stable(6.2f) == BulkEvent::ESTIMATE && d.sample_pieces() == 30, "31 piezas no amplían");
}

static void test_bulk_page()
{
    const char *const labels[] = {"Iniciar", "Ajustes"};
    MenuView v;
    BulkPageData data = {};
    data.entry = 30;
    BulkConfig c = uniform_labels();
    BulkCounter b;
    b.set_config(c);

    bulk_page_format(b, data, labels, 2, -1, &v);
    check(strcmp(v.lines[0], "GRANEL    Muestra 30") == 0 && strcmp(v.big, "----") == 0 &&
              strcmp(v.big_unit, "pz") == 0 && v.lines[2][0] == '\0',
          "granel detenido: muestra, sin número y sin objetivo");
    data.target = 5000;
    bulk_page_format(b, data, labels, 2, -1, &v);
    check(strcmp(v.lines[2], "Objetivo 5000") == 0, "granel detenido: objetivo activo a la vista");
    data.target = 0;

    b.start();
    data.net_mg = 12;
    bulk_page_format(b, data, labels, 2, 0, &v);
    check(strcmp(v.lines[0], "GRANEL Vacie bandeja") == 0 && strcmp(v.big, "0.01") == 0 &&
              strcmp(v.big_unit, "g") == 0 && v.hl_len > 0,
          "granel tarar: peso en g para ver el cero");

    b.tared();
    data.editing = true;
    bulk_page_format(b, data, labels, 2, 0, &v);
    check(strcmp(v.big, "30") == 0 && v.big_hl == 1 && strcmp(v.lines[1], "             [30] pz") == 0,
          "granel muestra: piezas en negativo al editar (corchetes en la LCD)");
    data.editing = false;

    b.set_sample(30, 6.0);
    bulk_page_format(b, data, labels, 2, -1, &v);
    check(strcmp(v.lines[0], "GRANEL EXACTO 100.0%") == 0 &&
              strcmp(v.big, "30") == 0 && strstr(v.lines[2], "Hasta ") != nullptr && strncmp(v.lines[2], "+-", 2) != 0,
          "granel contando exacto: sin ~, probabilidad arriba y pista de la muestra");

    b.on_stable(1000.0f);
    bulk_page_format(b, data, labels, 2, -1, &v);
    check(strncmp(v.big, "~5000", 5) == 0 && strstr(v.lines[0], "ESTIMADO") != nullptr &&
              strncmp(v.lines[2], "+-", 2) == 0 && view_fits(v),
          "granel estimación: ~, ESTIMADO y margen en el detalle");
    b.on_stable(0.0f);
    bulk_page_format(b, data, labels, 2, -1, &v);
    check(strcmp(v.big, "0") == 0, "granel: bandeja vacía es 0 pz");

    c.target = 5000;
    b.set_config(c);
    data.target = 5000;
    b.on_stable(980.0f);
    bulk_page_format(b, data, labels, 2, -1, &v);
    check(strstr(v.lines[2], "Faltan 100") != nullptr && view_fits(v), "granel objetivo: faltan");
    b.on_stable(1000.0f);
    bulk_page_format(b, data, labels, 2, -1, &v);
    check(strstr(v.lines[2], "Asegurar +") != nullptr && view_fits(v), "granel objetivo: asegurar");
    b.on_stable(1100.0f);
    bulk_page_format(b, data, labels, 2, -1, &v);
    check(strstr(v.lines[2], "OBJETIVO OK") != nullptr && view_fits(v), "granel objetivo: alcanzado");

    BulkCounter d;
    d.start();
    d.tared();
    d.set_sample(30, 6.0);
    data.target = 0;
    bulk_page_format(d, data, labels, 2, -1, &v);
    check(strstr(v.lines[2], "Pieza 0.2000 g") != nullptr, "granel: sin ampliación se ve la pieza");
}

int main(int, char **)
{
    test_normal();
    test_sigma_upper();
    test_sample_stats();
    test_evaluate();
    test_conform_probability();
    test_monte_carlo();
    test_stability();
    test_sampler();
    test_end_to_end();
    test_session();
    test_count_page_sampling();
    test_sampler_margins();
    test_hx711_protocol();
    test_calibration();
    test_stability_rates();
    test_packer();
    test_count_page_packing();
    test_bulk();
    test_bulk_page();
    printf("%u comprobaciones, %u fallos (weigh)\n", checks, failures);
    return failures || checks == 0 ? 1 : 0;
}

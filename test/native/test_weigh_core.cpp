// Pruebas del núcleo de cálculo de la balanza (src/lib/weigh_core): detección
// de lectura estable, muestreo pieza a pieza, estadística y modelo de conteo.
// No depende de Arduino ni del resto del firmware.
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "lib/weigh_core/count_model.h"
#include "lib/weigh_core/sample_stats.h"
#include "lib/weigh_core/sampler.h"
#include "lib/weigh_core/stability.h"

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
    printf("%u comprobaciones, %u fallos (weigh)\n", checks, failures);
    return failures || checks == 0 ? 1 : 0;
}

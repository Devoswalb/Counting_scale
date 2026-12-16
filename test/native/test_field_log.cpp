// Pruebas del registro de campo (src/lib/field_log): tablas rotativas sobre un
// sistema de archivos en memoria, registro del muestreo y conversión a CSV.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "lib/datetime/datetime.h"
#include "lib/field_log/csv.h"
#include "lib/field_log/recorder.h"

using namespace flog;

static unsigned checks = 0;
static unsigned failures = 0;

static void check(bool condition, const char *description)
{
    checks++;
    if (!condition)
    {
        failures++;
        printf("FAIL: %s\n", description);
    }
}

// Sistema de archivos en memoria.
class MemFs : public LogFs
{
public:
    std::map<std::string, std::vector<uint8_t>> files;
    unsigned appends = 0;

    bool append(const char *path, const void *data, size_t len) override
    {
        appends++;
        const uint8_t *p = static_cast<const uint8_t *>(data);
        std::vector<uint8_t> &f = files[path];
        f.insert(f.end(), p, p + len);
        return true;
    }
    long size(const char *path) override
    {
        auto it = files.find(path);
        return it == files.end() ? -1 : static_cast<long>(it->second.size());
    }
    bool read(const char *path, size_t offset, void *buf, size_t len) override
    {
        auto it = files.find(path);
        if (it == files.end() || offset + len > it->second.size())
            return false;
        memcpy(buf, it->second.data() + offset, len);
        return true;
    }
    bool remove(const char *path) override
    {
        files.erase(path);
        return true;
    }
    bool rename(const char *from, const char *to) override
    {
        auto it = files.find(from);
        if (it == files.end())
            return false;
        files[to] = it->second;
        files.erase(from);
        return true;
    }
};

// --- Tabla rotativa ----------------------------------------------------------------

static void test_rotating_log()
{
    MemFs fs;
    RotatingLog log(&fs, "/t", sizeof(uint32_t), 4);
    check(log.count() == 0 && log.capacity() == 8 && !log.near_loss(), "vacía");
    uint32_t v = 0;
    check(!log.read(0, &v) && !log.read_last(&v), "vacía: nada que leer");

    for (uint32_t i = 1; i <= 4; i++)
        log.append(&i);
    check(log.count() == 4 && fs.size("/t.1") < 0, "4 filas en el actual");
    check(!log.near_loss(), "sin archivo anterior no se pierde nada");
    uint32_t five = 5;
    log.append(&five);
    check(log.count() == 5 && fs.size("/t.1") == 16 && fs.size("/t.0") == 4, "la 5.ª rota los archivos");
    check(log.read(0, &v) && v == 1 && log.read(4, &v) && v == 5 && log.read_last(&v) && v == 5, "orden conservado");

    for (uint32_t i = 6; i <= 8; i++)
        log.append(&i);
    check(log.near_loss(), "actual al 100 % con anterior: aviso");
    uint32_t nine = 9;
    log.append(&nine);
    check(log.count() == 5 && log.read(0, &v) && v == 5 && log.read_last(&v) && v == 9,
          "segunda rotación: se pierden las 4 más antiguas");
    check(!log.near_loss(), "actual con 1 de 4: sin aviso");

    // Corte de luz con un registro a medias.
    const uint8_t half[2] = {0xAA, 0xBB};
    fs.append("/t.0", half, sizeof(half));
    check(log.count() == 5 && log.read_last(&v) && v == 9, "registro a medias: se ignora");
    uint32_t ten = 10;
    log.append(&ten);
    check(fs.size("/t.0") == 4 && log.read_last(&v) && v == 10 && log.count() == 2,
          "tras el corte se empieza un archivo nuevo");

    check(log.clear() && log.count() == 0 && fs.files.empty(), "borrar");
}

// --- Registro del muestreo -------------------------------------------------------

static void run_sampling(weigh::SamplingSession &s, int pieces, double piece_g)
{
    s.start(true, 0.0f);
    double load = 0.0;
    for (int i = 0; i < pieces; i++)
    {
        load += piece_g + ((i % 3) - 1) * 0.2;
        s.on_stable(static_cast<float>(load));
    }
}

static void test_recorder()
{
    PieceState st;
    check(piece_state_for(weigh::SampleEvent::PIECE_ACCEPTED, &st) && st == PieceState::OK, "pieza: ok");
    check(piece_state_for(weigh::SampleEvent::TRAY_EMPTIED, &st) && st == PieceState::TRAY_EMPTIED, "vaciado");
    check(!piece_state_for(weigh::SampleEvent::SUSPECT_DOUBLE, &st) && !piece_state_for(weigh::SampleEvent::NONE, &st),
          "las preguntas se registran al responderlas");
    check(piece_state_resolved(weigh::SampleEvent::SUSPECT_DOUBLE, weigh::Decision::DISCARD) ==
                  PieceState::DOUBLE_DISCARDED &&
              piece_state_resolved(weigh::SampleEvent::SUSPECT_RANGE, weigh::Decision::ACCEPT) ==
                  PieceState::RANGE_COUNTED,
          "respuestas");

    MemFs fs;
    FieldRecorder rec(&fs);
    rec.init();
    check(!rec.piece(PieceState::OK, 12.0f, 300, 0), "sin sesión no se registran piezas");
    check(rec.begin(1000, 1764756000u) == 1 && rec.is_open(), "primera sesión: 1");
    check(rec.piece(PieceState::OK, 12.03f, 420, 2500) && rec.piece(PieceState::REMOVED, -12.0f, 380, 4000),
          "dos filas de piezas");

    weigh::SamplingSession s;
    run_sampling(s, 25, 12.0);
    s.finish();
    SessionContext ctx = {"1.2.3-test", 7, 80};
    check(rec.end(s, 61000, 1764756060u, ctx, false) && !rec.is_open(), "fin de sesión");
    check(!rec.end(s, 62000, 0, ctx, false), "una sesión se cierra una vez");

    SessionRecord r = {};
    check(rec.log(Table::SESSIONS).count() == 1 && rec.log(Table::SESSIONS).read(0, &r), "fila de sesión");
    check(r.session == 1 && r.start_epoch == 1764756000u && r.end_epoch == 1764756060u && r.duration_ms == 60000,
          "sesión: número, fechas y duración");
    check(strncmp(r.fw, "1.2.3-test", 16) == 0 && r.cal_id == 7 && r.adc_rate == 80, "contexto");
    check(r.target == 30 && r.risk_short_ppm == 1000 && r.risk_over_ppm == 50000 && r.piece_lo_pct == 50 &&
              r.piece_hi_pct == 150 && r.double_hi_pct == 250,
          "parámetros del muestreo");
    check(r.m == 25 && r.mean_cg > 1190 && r.mean_cg < 1210 && r.sd_cg > 0 && r.sd_sup_cg > r.sd_cg && r.cv_bp > 0,
          "estadística en centésimas");
    check((r.flags & SESSION_MODEL_VALID) && !(r.flags & SESSION_ABANDONED) && r.certainty_pm > 0 && r.max_viable > 0,
          "certeza y máximo viable");

    PieceRecord p;
    check(rec.log(Table::PIECES).read(0, &p) && p.session == 1 && p.i == 1 && p.t_ms == 1500 && p.weight_cg == 1203 &&
              p.settle_ms == 420 && p.state == static_cast<uint8_t>(PieceState::OK),
          "fila de pieza");
    check(rec.log(Table::PIECES).read(1, &p) && p.i == 2 && p.weight_cg == -1200, "retirada: peso negativo");

    // Pesadas del conteo de paquetes: con la sesión del último muestreo.
    weigh::Weighing w;
    w.package = 4;
    w.attempt = 2;
    w.net_g = 359.87f;
    w.result = s.model().evaluate(359.87, 30, s.config().risks);
    w.settle_ms = 610;
    w.k_real = 30;
    check(rec.package(w, 1764756100u), "pesada registrada");
    PackageRecord k;
    check(rec.log(Table::PACKAGES).read_last(&k) && k.session == 1 && k.package == 4 && k.attempt == 2 &&
              k.net_cg == 35987 && k.k_calc == w.result.k_hat && k.k_real == 30 && k.settle_ms == 610 &&
              k.result == static_cast<uint8_t>(w.result.verdict) && k.epoch == 1764756100u,
          "fila de paquete");
    w.k_real = weigh::K_REAL_UNKNOWN;
    rec.package(w, 0);
    rec.log(Table::PACKAGES).read_last(&k);
    check(k.k_real == K_REAL_NONE, "sin verificación: k_real vacío");
    FieldRecorder fresh(&fs);
    fresh.init();
    check(!fresh.package(w, 0), "sin muestreo desde el arranque no hay sesión para el paquete");

    // Abandonada.
    rec.begin(70000, 0);
    weigh::SamplingSession s2;
    run_sampling(s2, 5, 12.0);
    rec.end(s2, 80000, 0, ctx, true);
    rec.log(Table::SESSIONS).read_last(&r);
    check(r.session == 2 && (r.flags & SESSION_ABANDONED) && r.start_epoch == 0 && r.m == 5,
          "sesión abandonada, reloj sin ajustar");

    // El número sigue tras reiniciar y tras borrar.
    FieldRecorder again(&fs);
    again.init();
    check(again.begin(0, 0) == 3, "tras reiniciar: sesión 3");
    check(again.clear_all() && again.log(Table::PIECES).count() == 0 && again.log(Table::SESSIONS).count() == 0,
          "borrar las tablas");
    FieldRecorder after(&fs);
    after.init();
    check(after.begin(0, 0) == 4, "tras borrar, el número no se repite");

    // Lotes: resumen del conteo de paquetes.
    check(after.last_lot() == 0 && !after.lot_exists(7), "sin lotes");
    LotSummary ls;
    ls.lot = 7;
    ls.session = 4;
    ls.duration_s = 600;
    ls.target = 30;
    ls.stats.packages = 3;
    ls.stats.weighed = 3;
    ls.stats.weight_sum_g = 1080.6;
    ls.stats.weight_min_g = 359.9f;
    ls.stats.weight_max_g = 360.5f;
    ls.stats.pieces = 90;
    ls.m = 30;
    ls.unit_g = 12.004;
    ls.cv = 0.0312;
    ls.interrupted = true;
    check(after.lot(ls), "lote guardado");
    LotRecord lr;
    after.log(Table::LOTS).read_last(&lr);
    check(lr.lot == 7 && lr.session == 4 && lr.packages == 3 && lr.pieces == 90 && lr.mean_cg == 36020 &&
              lr.min_cg == 35990 && lr.max_cg == 36050 && lr.unit_cg == 1200 && lr.cv_bp == 312 &&
              (lr.flags & LOT_INTERRUPTED),
          "fila de lote: pesos en cg, muestra, interrumpido");
    ls.lot = 9;
    after.lot(ls);
    check(after.last_lot() == 9 && after.lot_exists(7) && !after.lot_exists(8), "último lote y lotes existentes");
    check(after.clear_all() && after.log(Table::LOTS).count() == 0, "borrar todo borra los lotes");
}

// --- CSV -----------------------------------------------------------------------------

static std::string collected;
static unsigned chunks = 0;

static bool collect(const char *chunk, size_t len, void *)
{
    collected.append(chunk, len);
    chunks++;
    return true;
}

static void test_csv()
{
    char line[256];
    PieceRecord p;
    memset(&p, 0, sizeof(p));
    p.session = 3;
    p.i = 7;
    p.t_ms = 15020;
    p.weight_cg = 1203;
    p.settle_ms = 420;
    p.state = static_cast<uint8_t>(PieceState::DOUBLE_DISCARDED);
    check(csv_row(Table::PIECES, &p, line, sizeof(line)) > 0 && strcmp(line, "3,7,15020,12.03,doble_descartada,420") == 0,
          "fila de pieza en CSV");
    p.weight_cg = -5;
    p.state = static_cast<uint8_t>(PieceState::REMOVED);
    csv_row(Table::PIECES, &p, line, sizeof(line));
    check(strcmp(line, "3,7,15020,-0.05,retirada,420") == 0, "peso negativo pequeño");
    check(csv_row(Table::PIECES, &p, line, 10) == 0, "sin sitio: 0");

    SessionRecord s;
    memset(&s, 0, sizeof(s));
    s.session = 12;
    DateTime dt = {2026, 12, 3, 10, 30, 5};
    s.start_epoch = datetime_to_epoch(&dt);
    s.duration_ms = 125400;
    memcpy(s.fw, "0123456789abcdef", 16); // los 16 caracteres, sin terminador
    s.target = 30;
    s.risk_short_ppm = 1000;
    s.risk_over_ppm = 50000;
    s.m = 40;
    s.mean_cg = 1203;
    s.cv_bp = 312;
    s.certainty_pm = 964;
    s.max_viable = 38;
    s.flags = SESSION_LIGHT_PIECES;
    csv_row(Table::SESSIONS, &s, line, sizeof(line));
    const std::string row(line);
    check(row.find("12,2026-12-03 10:30:05,,125,0123456789abcdef,") == 0, "sesión: fecha, fin vacío, fw de 16");
    check(row.find(",40,12.03,0.00,0.00,3.12,96.4,38,0,1,0") != std::string::npos, "sesión: estadística y marcas");

    size_t commas = 0;
    for (const char *c = csv_header(Table::SESSIONS); *c; c++)
        commas += *c == ',';
    size_t row_commas = 0;
    for (char c : row)
        row_commas += c == ',';
    check(commas == row_commas, "sesión: tantas columnas como la cabecera");

    PackageRecord k;
    memset(&k, 0, sizeof(k));
    k.session = 1;
    k.package = 2;
    k.attempt = 1;
    k.k_real = K_REAL_NONE;
    k.result = static_cast<uint8_t>(PackageResult::CONFORM);
    csv_row(Table::PACKAGES, &k, line, sizeof(line));
    check(strcmp(line, "1,2,1,,0.00,0,0.00,0,0,conforme,,0") == 0, "paquete sin k_real ni fecha");

    LotRecord l;
    memset(&l, 0, sizeof(l));
    l.lot = 42;
    l.session = 5;
    l.start_epoch = datetime_to_epoch(&dt);
    l.end_epoch = l.start_epoch + 1800;
    l.duration_s = 1800;
    l.packages = 42;
    l.target = 30;
    l.pieces = 1261;
    l.mean_cg = 15230;
    l.min_cg = 15100;
    l.max_cg = 15400;
    l.conform = 40;
    l.corrected = 2;
    l.doubtful = 1;
    l.verified = 1;
    l.m = 30;
    l.unit_cg = 507;
    l.cv_bp = 412;
    csv_row(Table::LOTS, &l, line, sizeof(line));
    const std::string lot_row(line);
    check(lot_row == "0042,5,2026-12-03 10:30:05,2026-12-03 11:00:05,1800,84.0,normal,42,30,1261,152.30,151.00,"
                     "154.00,40,2,1,1,0,30,5.07,4.12",
          "lote en CSV: número de 4 cifras, paquetes por hora");
    size_t lot_commas = 0, lot_header_commas = 0;
    for (char c : lot_row)
        lot_commas += c == ',';
    for (const char *c = csv_header(Table::LOTS); *c; c++)
        lot_header_commas += *c == ',';
    check(lot_commas == lot_header_commas && strcmp(csv_file_name(Table::LOTS), "lotes.csv") == 0,
          "lote: tantas columnas como la cabecera");
    l.flags = LOT_INTERRUPTED;
    l.start_epoch = l.end_epoch = 0;
    l.duration_s = 0;
    csv_row(Table::LOTS, &l, line, sizeof(line));
    check(strncmp(line, "0042,5,,,0,0.0,interrumpido,", 28) == 0, "lote sin reloj e interrumpido");

    // Tabla completa a trozos.
    MemFs fs;
    RotatingLog log(&fs, "/pz", sizeof(PieceRecord), 1024);
    p.state = 0;
    for (uint16_t i = 1; i <= 100; i++)
    {
        p.i = i;
        p.weight_cg = 1200 + i;
        log.append(&p);
    }
    collected.clear();
    chunks = 0;
    check(csv_stream(log, Table::PIECES, collect, nullptr), "CSV completo");
    size_t lines = 0;
    for (char c : collected)
        lines += c == '\n';
    check(lines == 101 && chunks > 1, "cabecera + 100 filas, en varios trozos");
    check(collected.find("sesion,i,t_ms,peso_g,estado,t_estab_ms\r\n3,1,15020,12.01,ok,420\r\n") == 0,
          "empieza por la cabecera y la primera fila");
    check(collected.size() > 20 && collected.compare(collected.size() - 26, 26, "3,100,15020,13.00,ok,420\r\n") == 0,
          "termina en la última fila");

    RotatingLog empty(&fs, "/none", sizeof(PieceRecord), 8);
    collected.clear();
    csv_stream(empty, Table::PIECES, collect, nullptr);
    check(collected == std::string(csv_header(Table::PIECES)) + "\r\n", "tabla vacía: solo la cabecera");
}

int main(int, char **)
{
    test_rotating_log();
    test_recorder();
    test_csv();
    printf("%u comprobaciones, %u fallos (fieldlog)\n", checks, failures);
    return failures || checks == 0 ? 1 : 0;
}

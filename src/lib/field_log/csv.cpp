#include "csv.h"

#include <stdio.h>
#include <string.h>

#include "lib/datetime/datetime.h"

namespace flog
{

namespace
{
const char *const PIECE_STATE_NAMES[] = {
    "ok", "doble_contada", "doble_descartada", "rango_contada", "rango_descartada",
    "retirada", "retirada_no_coincide", "bandeja_fuera", "vaciada", "incoherentes"};
static_assert(sizeof(PIECE_STATE_NAMES) / sizeof(PIECE_STATE_NAMES[0]) == static_cast<size_t>(PieceState::COUNT),
              "un nombre por PieceState");

const char *const RESULT_NAMES[] = {"conforme", "faltan", "sobran", "dudoso", "invalido"};
static_assert(sizeof(RESULT_NAMES) / sizeof(RESULT_NAMES[0]) == static_cast<size_t>(PackageResult::COUNT),
              "un nombre por PackageResult");

// Valor fijo con `decimals` decimales: 1234 con 2 → "12.34", −5 → "-0.05".
void fixed(char *out, size_t size, long value, int decimals)
{
    long div = 1;
    for (int i = 0; i < decimals; i++)
        div *= 10;
    const bool neg = value < 0;
    const unsigned long a = neg ? static_cast<unsigned long>(-value) : static_cast<unsigned long>(value);
    snprintf(out, size, "%s%lu.%0*lu", neg ? "-" : "", a / div, decimals, a % div);
}

void date(char *out, size_t size, uint32_t epoch)
{
    if (epoch == 0)
    {
        out[0] = '\0';
        return;
    }
    DateTime dt;
    datetime_from_epoch(epoch, &dt);
    snprintf(out, size, "%04u-%02u-%02u %02u:%02u:%02u", dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second);
}

size_t finish(int n, size_t size)
{
    return (n < 0 || static_cast<size_t>(n) >= size) ? 0 : static_cast<size_t>(n);
}

size_t session_row(const SessionRecord &r, char *out, size_t size)
{
    char start[32], end[32], mean[16], sd[16], sd_sup[16], cv[12], cert[12], bag[12];
    date(start, sizeof(start), r.start_epoch);
    date(end, sizeof(end), r.end_epoch);
    fixed(mean, sizeof(mean), r.mean_cg, 2);
    fixed(sd, sizeof(sd), r.sd_cg, 2);
    fixed(sd_sup, sizeof(sd_sup), r.sd_sup_cg, 2);
    fixed(cv, sizeof(cv), r.cv_bp, 2);
    fixed(cert, sizeof(cert), r.certainty_pm, 1);
    fixed(bag, sizeof(bag), r.bag_sd_cg, 2);
    char fw[sizeof(r.fw) + 1];
    memcpy(fw, r.fw, sizeof(r.fw));
    fw[sizeof(r.fw)] = '\0';
    const int n = snprintf(out, size, "%u,%s,%s,%lu,%s,%u,%u,%lu,%lu,%s,%u,%u,%u,%u,%u,%s,%s,%s,%s,%s,%u,%d,%d,%d",
                           r.session, start, end, static_cast<unsigned long>(r.duration_ms / 1000), fw, r.cal_id,
                           r.target, static_cast<unsigned long>(r.risk_short_ppm),
                           static_cast<unsigned long>(r.risk_over_ppm), bag, r.piece_lo_pct, r.piece_hi_pct,
                           r.double_hi_pct, r.adc_rate, r.m, mean, sd, sd_sup, cv, cert, r.max_viable,
                           (r.flags & SESSION_OVER_CAPACITY) ? 1 : 0, (r.flags & SESSION_LIGHT_PIECES) ? 1 : 0,
                           (r.flags & SESSION_ABANDONED) ? 1 : 0);
    return finish(n, size);
}

size_t piece_row(const PieceRecord &r, char *out, size_t size)
{
    char w[16];
    fixed(w, sizeof(w), r.weight_cg, 2);
    const char *state = r.state < static_cast<uint8_t>(PieceState::COUNT) ? PIECE_STATE_NAMES[r.state] : "?";
    const int n = snprintf(out, size, "%u,%u,%lu,%s,%s,%u", r.session, r.i, static_cast<unsigned long>(r.t_ms), w,
                           state, r.settle_ms);
    return finish(n, size);
}

size_t package_row(const PackageRecord &r, char *out, size_t size)
{
    char t[32], net[16], pk[12], kreal[8];
    date(t, sizeof(t), r.epoch);
    fixed(net, sizeof(net), r.net_cg, 2);
    fixed(pk, sizeof(pk), r.p_k_bp, 2);
    if (r.k_real == K_REAL_NONE)
        kreal[0] = '\0';
    else
        snprintf(kreal, sizeof(kreal), "%u", r.k_real);
    const char *res = r.result < static_cast<uint8_t>(PackageResult::COUNT) ? RESULT_NAMES[r.result] : "?";
    const int n = snprintf(out, size, "%u,%u,%u,%s,%s,%u,%s,%lu,%lu,%s,%s,%u", r.session, r.package, r.attempt, t, net,
                           r.k_calc, pk, static_cast<unsigned long>(r.p_short_ppm),
                           static_cast<unsigned long>(r.p_over_ppm), res, kreal, r.settle_ms);
    return finish(n, size);
}
size_t lot_row(const LotRecord &r, char *out, size_t size)
{
    char start[32], end[32], rate[16], mean[16], lo[16], hi[16], unit[16], cv[12];
    date(start, sizeof(start), r.start_epoch);
    date(end, sizeof(end), r.end_epoch);
    // Paquetes por hora, con un decimal.
    const long rate_d = r.duration_s ? static_cast<long>((static_cast<uint64_t>(r.packages) * 36000UL + r.duration_s / 2) / r.duration_s) : 0;
    fixed(rate, sizeof(rate), rate_d, 1);
    fixed(mean, sizeof(mean), r.mean_cg, 2);
    fixed(lo, sizeof(lo), r.min_cg, 2);
    fixed(hi, sizeof(hi), r.max_cg, 2);
    fixed(unit, sizeof(unit), r.unit_cg, 2);
    fixed(cv, sizeof(cv), r.cv_bp, 2);
    const int n = snprintf(out, size, "%04u,%u,%s,%s,%lu,%s,%s,%u,%u,%lu,%s,%s,%s,%u,%u,%u,%u,%u,%u,%s,%s", r.lot,
                           r.session, start, end, static_cast<unsigned long>(r.duration_s), rate,
                           (r.flags & LOT_INTERRUPTED) ? "interrumpido" : "normal", r.packages, r.target,
                           static_cast<unsigned long>(r.pieces), mean, lo, hi, r.conform, r.corrected, r.doubtful,
                           r.verified, r.mismatches, r.m, unit, cv);
    return finish(n, size);
}
} // namespace

const char *csv_header(Table table)
{
    switch (table)
    {
    case Table::SESSIONS:
        return "sesion,inicio,fin,duracion_s,fw,cal_id,objetivo,riesgo_corto_ppm,riesgo_regalo_ppm,sd_bolsa_g,"
               "pieza_min_pct,pieza_max_pct,doble_max_pct,lecturas_s,m,media_g,sd_g,sd_sup_g,cv_pct,"
               "certeza_obj_pct,max_viable,excede_capacidad,piezas_ligeras,abandonada";
    case Table::PIECES:
        return "sesion,i,t_ms,peso_g,estado,t_estab_ms";
    case Table::LOTS:
        return "lote,sesion,inicio,fin,duracion_s,paquetes_h,cierre,paquetes,objetivo,piezas,peso_prom_g,"
               "peso_min_g,peso_max_g,conformes,corregidos,dudosos,verificados,fallos_verif,muestra_m,"
               "peso_unit_g,cv_pct";
    default:
        return "sesion,paquete,intento,t,peso_neto_g,k_calc,p_k_pct,p_corto_ppm,p_regalo_ppm,resultado,k_real,"
               "t_estab_ms";
    }
}

const char *csv_file_name(Table table)
{
    switch (table)
    {
    case Table::SESSIONS:
        return "sesiones.csv";
    case Table::PIECES:
        return "piezas.csv";
    case Table::LOTS:
        return "lotes.csv";
    default:
        return "paquetes.csv";
    }
}

const char *piece_state_name(PieceState state)
{
    return state < PieceState::COUNT ? PIECE_STATE_NAMES[static_cast<uint8_t>(state)] : "?";
}

const char *package_result_name(PackageResult result)
{
    return result < PackageResult::COUNT ? RESULT_NAMES[static_cast<uint8_t>(result)] : "?";
}

size_t csv_row(Table table, const void *record, char *out, size_t size)
{
    switch (table)
    {
    case Table::SESSIONS:
        return session_row(*static_cast<const SessionRecord *>(record), out, size);
    case Table::PIECES:
        return piece_row(*static_cast<const PieceRecord *>(record), out, size);
    case Table::LOTS:
        return lot_row(*static_cast<const LotRecord *>(record), out, size);
    default:
        return package_row(*static_cast<const PackageRecord *>(record), out, size);
    }
}

bool csv_stream(const RotatingLog &log, Table table, CsvEmit emit, void *ctx)
{
    static const size_t CHUNK = 1024;
    char buf[CHUNK + 256];
    size_t len = static_cast<size_t>(snprintf(buf, sizeof(buf), "%s\r\n", csv_header(table)));
    uint8_t record[sizeof(SessionRecord)]; // el más grande
    const uint32_t n = log.count();
    for (uint32_t i = 0; i < n; i++)
    {
        if (!log.read(i, record))
            break;
        const size_t row = csv_row(table, record, buf + len, sizeof(buf) - len - 2);
        if (row == 0)
            continue;
        len += row;
        buf[len++] = '\r';
        buf[len++] = '\n';
        if (len >= CHUNK)
        {
            if (!emit(buf, len, ctx))
                return false;
            len = 0;
        }
    }
    return len == 0 || emit(buf, len, ctx);
}

} // namespace flog

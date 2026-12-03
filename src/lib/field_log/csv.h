#pragma once

#include <stddef.h>

#include "records.h"
#include "rotating_log.h"

// Conversión de los registros a CSV: coma como separador, punto decimal, una
// fila de cabecera y fin de línea \r\n. Fechas "AAAA-MM-DD hh:mm:ss" (vacías si
// el reloj no estaba ajustado).

namespace flog
{

const char *csv_header(Table table);          // sin fin de línea
const char *csv_file_name(Table table);       // "sesiones.csv", ...
const char *piece_state_name(PieceState state);
const char *package_result_name(PackageResult result);

// Una fila (sin fin de línea). Devuelve su longitud, o 0 si no cabe.
size_t csv_row(Table table, const void *record, char *out, size_t size);

// Recorre la tabla y entrega el CSV a trozos de hasta ~1 KB.
typedef bool (*CsvEmit)(const char *chunk, size_t len, void *ctx);
bool csv_stream(const RotatingLog &log, Table table, CsvEmit emit, void *ctx);

} // namespace flog

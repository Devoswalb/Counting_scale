#pragma once
#include <stdbool.h>
#include "core/model/token_types.h"   // ← necesario
#include "core/model/event_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// Motor principal reutilizable. `source` indica quién envía el comando.
bool parser_process_tokens(Token *typed, int token_count, EventSource source);

// Entrada CLI (origen EVT_SRC_SERIAL)
void parser_parse_line(const char *line);

// Línea → evento validado (sintaxis y semántica), sin encolarlo. Imprime el
// motivo si falla. Sirve para comprobar un comando antes de usarlo.
bool parser_build_event(const char *line, Event *out);

// Valida la línea y encola el evento con el origen indicado.
bool parser_submit_line(const char *line, EventSource source);

#ifdef __cplusplus
}
#endif
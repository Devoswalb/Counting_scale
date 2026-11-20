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

#ifdef __cplusplus
}
#endif
#pragma once

//#include <stdint.h>
#include "core/model/event_types.h"
#include "core/event/event_queue.h"

typedef enum
{
    ANSI_IDLE,
    ANSI_ESC,
    ANSI_BRACKET,
    ANSI_NUMBER,
    ANSI_IGNORE
} AnsiState;



/* ===== Inicialización ===== */
void serial_init(void);

/* ===== Actualización periódica ===== */
void serial_update(void);

/* ===== Salida básica ===== */
void serial_write(const char *msg);
void serial_writeln(const char *msg);

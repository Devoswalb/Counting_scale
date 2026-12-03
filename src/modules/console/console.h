#pragma once

#include <stdint.h>

// Niveles de la consola: cada nivel incluye los anteriores.
//   SILENT  solo respuestas a comandos (MSG_OUT) y avisos de arranque (MSG_FORCE)
//   QUIET   + errores (MSG_ERR)
//   LOG     + eventos: cambios de estado, homing, configuración guardada (MSG_LOG)
//   DEBUG   + trazas de depuración (MSG_DBG)
typedef enum
{
    CONSOLE_SILENT = 0,
    CONSOLE_QUIET,
    CONSOLE_LOG,
    CONSOLE_DEBUG,
    CONSOLE_LEVEL_COUNT
} ConsoleLevel;

#define CONSOLE_DEFAULT_LEVEL CONSOLE_LOG

typedef enum
{
    MSG_OUT = 0, // respuesta a un comando: sin prefijo, siempre visible
    MSG_ERR,     // [ERR] visible desde QUIET
    MSG_LOG,     // [LOG] visible desde LOG
    MSG_DBG,     // [DBG] visible solo en DEBUG
    MSG_FORCE,   // [FRC] siempre visible (arranque)
} MessageType;

void Console_SetLevel(ConsoleLevel level);
ConsoleLevel Console_GetLevel(void);
const char *Console_LevelName(ConsoleLevel level);

// Pide mostrar el prompt ">> " en la próxima llamada a Console_Update().
// También se vuelve a mostrar solo tras cualquier mensaje impreso después de él.
void Console_RequestPrompt(void);

// Mensajes emitidos de un tipo desde el arranque (también los filtrados por
// el nivel). La FSM lo usa para saber si un comando respondió o falló.
uint32_t Console_MessageCount(MessageType type);
void Console_Update(void);

// Mensajes de más de 127 caracteres se recortan.
void Console_Print(MessageType type, const char *format, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;

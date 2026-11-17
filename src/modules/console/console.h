#pragma once

typedef enum {
    CONSOLE_NONE = 0,
    CONSOLE_LOG,    
    CONSOLE_DBG,
    CONSOLE_ALL,
    CONSOLE_ERR
} ConsoleMode;

typedef enum {
    MSG_NONE =0,
    MSG_LOG,
    MSG_DBG,
    MSG_FORCE,
    MSG_ERR,
    
} MessageType;

void Console_SetMode(ConsoleMode mode);

// Pide mostrar el prompt ">> " en la próxima llamada a Console_Update().
void Console_RequestPrompt(void);
void Console_Update(void);
void Console_Print(MessageType type, const char *format, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;

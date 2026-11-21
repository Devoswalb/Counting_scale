#pragma once

#include <stdint.h>

// Sesión de la consola por red (telnet): lógica pura, sin sockets.
//
// - Al abrir pide la contraseña. El servidor hace el eco (IAC WILL ECHO), así
//   que la contraseña no se ve. Tras SESSION_MAX_ATTEMPTS fallos, o si no se
//   escribe en SESSION_LOGIN_TIMEOUT_MS, se cierra.
// - Autenticada, cada línea se envía al parser con origen EVT_SRC_NET y toda la
//   salida de la consola se copia al cliente (Transport_SetMirror).
// - Sin actividad durante SESSION_IDLE_TIMEOUT_MS, se cierra.
// - Los comandos de negociación telnet (IAC ...) y las secuencias ANSI de las
//   teclas se descartan.

#define SESSION_MAX_ATTEMPTS 3
#define SESSION_LOGIN_TIMEOUT_MS 60000UL
#define SESSION_IDLE_TIMEOUT_MS 900000UL // 15 min

typedef struct
{
    void (*send)(const char *text); // escribir al cliente
    void (*close)(void);            // cerrar la conexión
} SessionIO;

void session_open(const SessionIO *io, const char *password, uint32_t now);
void session_feed(uint8_t byte, uint32_t now);
void session_tick(uint32_t now);
void session_end(void); // el cliente cerró la conexión

bool session_active(void);
bool session_authenticated(void);

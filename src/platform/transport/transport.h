#pragma once

// Salida de texto de la consola: puerto serie y, si hay una sesión abierta,
// una copia hacia la consola por red (Transport_SetMirror).

void Transport_Send(const char *format, ...);
void Transport_Write(const char* msg);
void Transport_Writeln(const char* msg);

// Copia de toda la salida (consola telnet autenticada). nullptr = ninguna.
typedef void (*TransportMirror)(const char *text);
void Transport_SetMirror(TransportMirror mirror);

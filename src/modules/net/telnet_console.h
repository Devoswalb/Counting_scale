#pragma once

// Consola por red (telnet, puerto TELNET_PORT): la misma consola que el puerto
// serie, con contraseña (modules/net/console_session.h). Una sesión a la vez.
//
// Solo escucha con WiFi conectada (lo arranca y lo para modules/net) y con una
// contraseña configurada (SET CONSOLE 0 PASS "..."); sin contraseña queda
// desactivada.

#define TELNET_PORT 23

void telnet_set_password(const char *password); // "" = consola por red desactivada
bool telnet_enabled(void);                       // hay contraseña

void telnet_start(void);  // la red está disponible
void telnet_stop(void);   // la red se ha perdido
void telnet_update(void); // en cada vuelta mientras hay red

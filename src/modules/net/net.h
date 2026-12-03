#pragma once

#include <stddef.h>
#include <stdint.h>

// Red WiFi (modo estación) y dashboard web informativo.
//
// - net_start() pide la conexión y vuelve enseguida: el loop no se bloquea y
//   la máquina funciona igual con o sin red.
// - Si la red no aparece, rechaza la clave o se pierde, se reintenta cada
//   NET_RETRY_MS. Un intento que no conecta en NET_CONNECT_TIMEOUT_MS cuenta
//   como fallido.
// - Con conexión se sirve el dashboard (modules/net/web_dashboard): página en
//   http://<IP>/ y estado en JSON en http://<IP>/api/status. Solo lectura.
// - También la consola por red (modules/net/telnet_console), si tiene contraseña.

#define NET_CONNECT_TIMEOUT_MS 20000
#define NET_RETRY_MS 10000
#define NET_SSID_MAX 32 // estándar WiFi
#define NET_PASS_MIN 8  // WPA2 (una red abierta no lleva clave)

typedef enum
{
    NET_OFF = 0,    // WiFi apagada
    NET_CONNECTING, // conectando
    NET_CONNECTED,  // con IP: dashboard disponible
    NET_RETRY       // fallo: esperando para reintentar
} NetState;

void net_init(void);
bool net_start(const char *ssid, const char *pass); // false sin SSID
void net_stop(void);
void net_update(void); // en cada vuelta del loop (atiende también el dashboard)

NetState net_state(void);
const char *net_state_name(NetState state);
bool net_ip(char *out, size_t size); // false sin conexión
int32_t net_rssi(void);
void net_mac(char *out, size_t size);

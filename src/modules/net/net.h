#pragma once

#include <stddef.h>
#include <stdint.h>

// Red WiFi (modo estación) y dashboard web informativo.
//
// - net_start_list() pide la conexión y vuelve enseguida: el loop no se
//   bloquea y la máquina funciona igual con o sin red.
// - Con varias redes conocidas busca primero (NET_SCANNING) y prueba las que
//   están al alcance de mejor a peor señal. Con una sola, conecta directo
//   (sirve también para una red oculta).
// - Si ninguna conecta, o la conexión se pierde, se reintenta cada
//   NET_RETRY_MS (buscando de nuevo). Un intento que no conecta en
//   NET_CONNECT_TIMEOUT_MS cuenta como fallido.
// - net_scan() busca las redes disponibles para mostrarlas, también sin red
//   pedida (enciende la radio y la apaga al terminar).
// - Con conexión se sirve el dashboard (modules/net/web_dashboard): página en
//   http://<IP>/ y estado en JSON en http://<IP>/api/status. Solo lectura.
// - También la consola por red (modules/net/telnet_console), si tiene contraseña.

#define NET_CONNECT_TIMEOUT_MS 20000
#define NET_RETRY_MS 10000
#define NET_SSID_MAX 32 // estándar WiFi
#define NET_PASS_MIN 8  // WPA2 (una red abierta no lleva clave)
#define NET_PASS_MAX 63
#define NET_NETWORKS 4   // redes conocidas
#define NET_SCAN_MAX 16  // redes que se guardan de una búsqueda

typedef enum
{
    NET_OFF = 0,    // WiFi apagada
    NET_CONNECTING, // conectando
    NET_CONNECTED,  // con IP: dashboard disponible
    NET_RETRY,      // fallo: esperando para reintentar
    NET_SCANNING    // buscando la mejor red conocida
} NetState;

// Red conocida: SSID y clave ("" = red abierta).
typedef struct
{
    const char *ssid;
    const char *pass;
} NetCandidate;

// Red hallada en una búsqueda.
typedef struct
{
    char ssid[NET_SSID_MAX + 1];
    int32_t rssi; // dBm
    bool open;    // sin clave
} NetScanEntry;

typedef enum
{
    NET_SCAN_NONE = 0, // nunca se buscó
    NET_SCAN_RUNNING,
    NET_SCAN_DONE,
    NET_SCAN_FAILED
} NetScanState;

void net_init(void);
// Conecta a la mejor de las redes (las de SSID vacío se ignoran); false si
// no hay ninguna. Copia los datos.
bool net_start_list(const NetCandidate *list, uint8_t count);
bool net_start(const char *ssid, const char *pass); // una sola red; false sin SSID
void net_stop(void);
const char *net_ssid(void); // red en uso o en intento ("" sin red)

// Búsqueda de redes para mostrar. `report`: al terminar llama al aviso de
// net_set_scan_listener (la consola imprime la lista).
bool net_scan(bool report);
NetScanState net_scan_state(void);
uint8_t net_scan_count(void);
const NetScanEntry *net_scan_entry(uint8_t i); // de mejor a peor señal, sin repetir SSID
uint32_t net_scan_revision(void);              // sube con cada búsqueda terminada
void net_set_scan_listener(void (*listener)(void));
void net_update(void); // en cada vuelta del loop (atiende también el dashboard)

NetState net_state(void);
const char *net_state_name(NetState state);
bool net_ip(char *out, size_t size); // false sin conexión
int32_t net_rssi(void);
void net_mac(char *out, size_t size);

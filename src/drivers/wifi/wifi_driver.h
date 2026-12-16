#pragma once

#include <stddef.h>
#include <stdint.h>

// Envoltorio de la WiFi del ESP32 en modo estación (cliente de una red).
// Ninguna función bloquea: la conexión avanza sola y se consulta con
// wifi_drv_status().

typedef enum
{
    WIFI_DRV_IDLE = 0,   // sin conexión pedida
    WIFI_DRV_CONNECTING, // conectando (o reconectando)
    WIFI_DRV_CONNECTED,  // conectada, con IP
    WIFI_DRV_FAILED      // red no encontrada o clave rechazada
} WifiDrvStatus;

bool wifi_drv_begin(const char *ssid, const char *pass); // pass "" = red abierta
void wifi_drv_stop(void);
WifiDrvStatus wifi_drv_status(void);

// Motivo de la última desconexión del intento en curso, en texto corto
// ("wrong password?", "network not found"...), y su código del ESP-IDF
// (0 = ninguno). Con un motivo definitivo, wifi_drv_status() da FAILED sin
// esperar al tiempo máximo.
const char *wifi_drv_fail_reason(void);
uint8_t wifi_drv_fail_code(void);

bool wifi_drv_ip(char *out, size_t size); // "192.168.1.50"; false sin conexión
int32_t wifi_drv_rssi(void);              // dBm (0 sin conexión)
void wifi_drv_mac(char *out, size_t size); // "AA:BB:CC:DD:EE:FF"

// Búsqueda de redes, sin bloquear: wifi_drv_scan_start() la pide (enciende la
// radio si hacía falta) y wifi_drv_scan_status() dice cuándo terminó. No
// pedirla mientras se conecta.
typedef enum
{
    WIFI_DRV_SCAN_IDLE = 0, // sin búsqueda
    WIFI_DRV_SCAN_RUNNING,
    WIFI_DRV_SCAN_DONE,     // resultados listos (wifi_drv_scan_entry)
    WIFI_DRV_SCAN_FAILED
} WifiScanStatus;

bool wifi_drv_scan_start(void);
WifiScanStatus wifi_drv_scan_status(int *count); // count: redes halladas (con DONE)
bool wifi_drv_scan_entry(int i, char *ssid, size_t size, int32_t *rssi, bool *open);
void wifi_drv_scan_end(bool radio_off); // libera los resultados; radio_off: apaga la radio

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

bool wifi_drv_ip(char *out, size_t size); // "192.168.1.50"; false sin conexión
int32_t wifi_drv_rssi(void);              // dBm (0 sin conexión)
void wifi_drv_mac(char *out, size_t size); // "AA:BB:CC:DD:EE:FF"

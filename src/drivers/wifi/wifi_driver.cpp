#include "wifi_driver.h"

#include <WiFi.h>
#include <esp_mac.h>
#include <stdio.h>
#include <string.h>

static bool requested = false;
static volatile uint8_t last_reason = 0; // motivo de la última desconexión (wifi_err_reason_t)
static bool handler_set = false;

static void on_disconnected(WiFiEvent_t event, WiFiEventInfo_t info)
{
    (void)event;
    last_reason = info.wifi_sta_disconnected.reason;
}

// Motivos que no se arreglan reintentando la misma red.
static bool definitive(uint8_t reason)
{
    switch (reason)
    {
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_NO_AP_FOUND:
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
        return true;
    default:
        return false;
    }
}

bool wifi_drv_begin(const char *ssid, const char *pass)
{
    if (!ssid || !ssid[0])
        return false;
    if (!handler_set)
    {
        WiFi.onEvent(on_disconnected, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
        handler_set = true;
    }
    last_reason = 0;
    WiFi.persistent(false);   // las credenciales las guarda el firmware, no el núcleo
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.disconnect(false);
    WiFi.begin(ssid, (pass && pass[0]) ? pass : nullptr);
    requested = true;
    return true;
}

void wifi_drv_stop(void)
{
    requested = false;
    WiFi.scanDelete();
    WiFi.disconnect(true); // también apaga la radio
    WiFi.mode(WIFI_OFF);
}

WifiDrvStatus wifi_drv_status(void)
{
    if (!requested)
        return WIFI_DRV_IDLE;
    const wl_status_t st = WiFi.status();
    if (st != WL_CONNECTED && definitive(last_reason))
        return WIFI_DRV_FAILED;
    switch (st)
    {
    case WL_CONNECTED:
        return WIFI_DRV_CONNECTED;
    case WL_NO_SSID_AVAIL:
    case WL_CONNECT_FAILED:
        return WIFI_DRV_FAILED;
    default:
        return WIFI_DRV_CONNECTING;
    }
}

uint8_t wifi_drv_fail_code(void)
{
    return last_reason;
}

const char *wifi_drv_fail_reason(void)
{
    switch (last_reason)
    {
    case 0:
        return "no answer from the network";
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
        return "wrong password?";
    case WIFI_REASON_NO_AP_FOUND:
        return "network not found (5 GHz only or out of range?)";
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
        return "security not supported (WPA3-only or enterprise?)";
    case WIFI_REASON_ASSOC_FAIL:
    case WIFI_REASON_CONNECTION_FAIL:
    case WIFI_REASON_ASSOC_TOOMANY:
        return "the router refused the connection";
    case WIFI_REASON_BEACON_TIMEOUT:
        return "signal lost";
    default:
        return "disconnected";
    }
}

bool wifi_drv_ip(char *out, size_t size)
{
    if (!out || size == 0)
        return false;
    out[0] = '\0';
    if (wifi_drv_status() != WIFI_DRV_CONNECTED)
        return false;
    strncpy(out, WiFi.localIP().toString().c_str(), size - 1);
    out[size - 1] = '\0';
    return true;
}

int32_t wifi_drv_rssi(void)
{
    return wifi_drv_status() == WIFI_DRV_CONNECTED ? WiFi.RSSI() : 0;
}

bool wifi_drv_scan_start(void)
{
    if (WiFi.getMode() == WIFI_OFF)
    {
        WiFi.persistent(false);
        WiFi.mode(WIFI_STA);
    }
    WiFi.scanDelete();
    return WiFi.scanNetworks(true /* sin bloquear */, false /* sin ocultas */) == WIFI_SCAN_RUNNING;
}

WifiScanStatus wifi_drv_scan_status(int *count)
{
    const int16_t n = WiFi.scanComplete();
    if (count)
        *count = n > 0 ? n : 0;
    if (n == WIFI_SCAN_RUNNING) // de WiFi.h: -1
        return WIFI_DRV_SCAN_RUNNING;
    if (n >= 0)
        return WIFI_DRV_SCAN_DONE;
    return WIFI_DRV_SCAN_FAILED;
}

bool wifi_drv_scan_entry(int i, char *ssid, size_t size, int32_t *rssi, bool *open)
{
    if (i < 0 || i >= WiFi.scanComplete() || !ssid || size == 0)
        return false;
    strncpy(ssid, WiFi.SSID(i).c_str(), size - 1);
    ssid[size - 1] = 0;
    if (rssi)
        *rssi = WiFi.RSSI(i);
    if (open)
        *open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
    return true;
}

void wifi_drv_scan_end(bool radio_off)
{
    WiFi.scanDelete();
    if (radio_off && !requested)
        WiFi.mode(WIFI_OFF);
}

void wifi_drv_mac(char *out, size_t size)
{
    if (!out || size == 0)
        return;
    // De la eFuse: válida aunque la radio esté apagada.
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(out, size, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

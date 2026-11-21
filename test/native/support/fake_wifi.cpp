#include "fake_wifi.h"

#include <stdio.h>
#include <string.h>
#include "modules/net/web_dashboard.h"
#include "modules/net/telnet_console.h"

static WifiDrvStatus status = WIFI_DRV_IDLE;
static bool requested = false;
static unsigned begins = 0, stops = 0;
static unsigned web_starts = 0, web_stops = 0, web_updates = 0;
static std::string last_ssid, last_pass;

void fake_wifi_reset()
{
    status = WIFI_DRV_IDLE;
    requested = false;
    begins = stops = web_starts = web_stops = web_updates = 0;
    last_ssid.clear();
    last_pass.clear();
}

void fake_wifi_set_status(WifiDrvStatus s) { status = s; }
unsigned fake_wifi_begins() { return begins; }
unsigned fake_wifi_stops() { return stops; }
const std::string &fake_wifi_ssid() { return last_ssid; }
const std::string &fake_wifi_pass() { return last_pass; }
unsigned fake_web_starts() { return web_starts; }
unsigned fake_web_stops() { return web_stops; }
unsigned fake_web_updates() { return web_updates; }

// --- drivers/wifi/wifi_driver.h
bool wifi_drv_begin(const char *ssid, const char *pass)
{
    if (!ssid || !ssid[0])
        return false;
    ++begins;
    last_ssid = ssid;
    last_pass = pass ? pass : "";
    requested = true;
    status = WIFI_DRV_CONNECTING;
    return true;
}

void wifi_drv_stop()
{
    ++stops;
    requested = false;
    status = WIFI_DRV_IDLE;
}

WifiDrvStatus wifi_drv_status() { return requested ? status : WIFI_DRV_IDLE; }

bool wifi_drv_ip(char *out, size_t size)
{
    if (!out || size == 0)
        return false;
    out[0] = '\0';
    if (wifi_drv_status() != WIFI_DRV_CONNECTED)
        return false;
    snprintf(out, size, "%s", "10.0.0.5");
    return true;
}

int32_t wifi_drv_rssi() { return wifi_drv_status() == WIFI_DRV_CONNECTED ? -61 : 0; }
void wifi_drv_mac(char *out, size_t size) { snprintf(out, size, "%s", "AA:BB:CC:DD:EE:FF"); }

// --- modules/net/telnet_console.h (la sesión se prueba aparte)
static char telnet_pass[33] = "";
void telnet_set_password(const char *pass) { snprintf(telnet_pass, sizeof(telnet_pass), "%s", pass ? pass : ""); }
bool telnet_enabled() { return telnet_pass[0] != '\0'; }
void telnet_start() {}
void telnet_stop() {}
void telnet_update() {}

// --- modules/net/web_dashboard.h
void web_dashboard_start() { ++web_starts; }
void web_dashboard_stop() { ++web_stops; }
void web_dashboard_update() { ++web_updates; }

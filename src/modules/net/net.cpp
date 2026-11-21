#include "net.h"

#include <Arduino.h>
#include <string.h>

#include "drivers/wifi/wifi_driver.h"
#include "modules/console/console.h"
#include "telnet_console.h"
#include "web_dashboard.h"

static NetState state = NET_OFF;
static uint32_t since = 0; // inicio del estado actual
static char ssid[NET_SSID_MAX + 1];
static char pass[64];

static const char *const STATE_NAMES[] = {"OFF", "CONNECTING", "CONNECTED", "RETRY"};

static void enter(NetState next)
{
    if (state == NET_CONNECTED && next != NET_CONNECTED)
    {
        web_dashboard_stop();
        telnet_stop();
    }
    state = next;
    since = millis();
}

static void begin(void)
{
    wifi_drv_begin(ssid, pass);
    enter(NET_CONNECTING);
}

void net_init(void)
{
    state = NET_OFF;
    ssid[0] = pass[0] = '\0';
}

bool net_start(const char *new_ssid, const char *new_pass)
{
    if (!new_ssid || !new_ssid[0])
        return false;
    strncpy(ssid, new_ssid, sizeof(ssid) - 1);
    ssid[sizeof(ssid) - 1] = '\0';
    strncpy(pass, new_pass ? new_pass : "", sizeof(pass) - 1);
    pass[sizeof(pass) - 1] = '\0';
    Console_Print(MSG_LOG, "WIFI connecting to \"%s\"", ssid);
    begin();
    return true;
}

void net_stop(void)
{
    if (state == NET_OFF)
        return;
    enter(NET_OFF);
    wifi_drv_stop();
    Console_Print(MSG_LOG, "WIFI off");
}

void net_update(void)
{
    const uint32_t now = millis();
    switch (state)
    {
    case NET_CONNECTING:
    {
        const WifiDrvStatus st = wifi_drv_status();
        if (st == WIFI_DRV_CONNECTED)
        {
            enter(NET_CONNECTED);
            char ip[16];
            net_ip(ip, sizeof(ip));
            web_dashboard_start();
            telnet_start();
            Console_Print(MSG_LOG, "WIFI connected: dashboard http://%s/", ip);
        }
        else if (st == WIFI_DRV_FAILED || now - since >= NET_CONNECT_TIMEOUT_MS)
        {
            Console_Print(MSG_ERR, "WIFI \"%s\": %s, retry in %u s", ssid,
                          st == WIFI_DRV_FAILED ? "network not found or wrong password" : "timeout",
                          static_cast<unsigned>(NET_RETRY_MS / 1000));
            wifi_drv_stop();
            enter(NET_RETRY);
        }
        break;
    }
    case NET_CONNECTED:
        if (wifi_drv_status() != WIFI_DRV_CONNECTED)
        {
            Console_Print(MSG_ERR, "WIFI connection lost, reconnecting");
            enter(NET_CONNECTING); // el driver reintenta solo; si no, cuenta el timeout
        }
        else
        {
            web_dashboard_update();
            telnet_update();
        }
        break;
    case NET_RETRY:
        if (now - since >= NET_RETRY_MS)
            begin();
        break;
    default:
        break;
    }
}

NetState net_state(void)
{
    return state;
}

const char *net_state_name(NetState s)
{
    return s <= NET_RETRY ? STATE_NAMES[s] : "?";
}

bool net_ip(char *out, size_t size)
{
    return wifi_drv_ip(out, size);
}

int32_t net_rssi(void)
{
    return wifi_drv_rssi();
}

void net_mac(char *out, size_t size)
{
    wifi_drv_mac(out, size);
}

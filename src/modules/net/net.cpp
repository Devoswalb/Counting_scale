#include "net.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "drivers/wifi/wifi_driver.h"
#include "modules/console/console.h"
#include "telnet_console.h"
#include "web_dashboard.h"

static NetState state = NET_OFF;
static uint32_t since = 0; // inicio del estado actual

// Redes conocidas.
struct Candidate
{
    char ssid[NET_SSID_MAX + 1];
    char pass[NET_PASS_MAX + 1];
};
static Candidate candidates[NET_NETWORKS];
static uint8_t candidate_count = 0;

// Orden de prueba (índices en candidates) y la que se está probando.
static uint8_t order[NET_NETWORKS];
static uint8_t order_count = 0;
static uint8_t order_pos = 0;
static int8_t current = -1;

// Última búsqueda.
static NetScanEntry results[NET_SCAN_MAX];
static uint8_t result_count = 0;
static NetScanState scan_state = NET_SCAN_NONE;
static uint32_t scan_rev = 0;
static bool scan_wanted = false; // pedida mientras se conectaba
static bool scan_report = false;
static void (*scan_listener)(void) = nullptr;

static const char *const STATE_NAMES[] = {"OFF", "CONNECTING", "CONNECTED", "RETRY", "SCANNING"};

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

static void try_candidate(uint8_t index)
{
    current = static_cast<int8_t>(index);
    Console_Print(MSG_LOG, "WIFI connecting to \"%s\"", candidates[index].ssid);
    wifi_drv_begin(candidates[index].ssid, candidates[index].pass);
    enter(NET_CONNECTING);
}

static bool start_scan(void)
{
    if (!wifi_drv_scan_start())
    {
        scan_state = NET_SCAN_FAILED;
        scan_rev++;
        return false;
    }
    scan_state = NET_SCAN_RUNNING;
    return true;
}

// Elige la red: con una sola, directo; con varias, busca primero.
static void select_network(void)
{
    if (candidate_count == 1)
    {
        order[0] = 0;
        order_count = 1;
        order_pos = 0;
        try_candidate(0);
        return;
    }
    if (start_scan())
        enter(NET_SCANNING);
    else
        enter(NET_RETRY);
}

// Redes conocidas al alcance, de mejor a peor señal (los resultados ya
// vienen ordenados).
static void order_from_scan(void)
{
    order_count = 0;
    order_pos = 0;
    for (uint8_t r = 0; r < result_count && order_count < NET_NETWORKS; r++)
        for (uint8_t c = 0; c < candidate_count; c++)
            if (strcmp(results[r].ssid, candidates[c].ssid) == 0)
            {
                order[order_count++] = c;
                break;
            }
}

static void collect_scan(int found)
{
    result_count = 0;
    for (int i = 0; i < found; i++)
    {
        NetScanEntry e = {};
        if (!wifi_drv_scan_entry(i, e.ssid, sizeof(e.ssid), &e.rssi, &e.open) || !e.ssid[0])
            continue;
        // Sin repetir SSID: queda el de mejor señal.
        int pos = -1;
        for (uint8_t k = 0; k < result_count; k++)
            if (strcmp(results[k].ssid, e.ssid) == 0)
            {
                pos = k;
                break;
            }
        if (pos >= 0)
        {
            if (e.rssi <= results[pos].rssi)
                continue;
            results[pos] = e;
        }
        else if (result_count < NET_SCAN_MAX)
            pos = result_count++;
        else if (e.rssi > results[result_count - 1].rssi)
            pos = result_count - 1;
        else
            continue;
        results[pos] = e;
        // Mantener el orden de mejor a peor (inserción).
        for (uint8_t k = static_cast<uint8_t>(pos); k > 0 && results[k].rssi > results[k - 1].rssi; k--)
        {
            const NetScanEntry tmp = results[k];
            results[k] = results[k - 1];
            results[k - 1] = tmp;
        }
    }
    // Sin red pedida, la radio se apaga hasta la próxima búsqueda.
    wifi_drv_scan_end(state == NET_OFF);
    scan_state = NET_SCAN_DONE;
    scan_rev++;
    if (scan_report && scan_listener)
        scan_listener();
    scan_report = false;
}

static void update_scan(void)
{
    if (scan_state == NET_SCAN_RUNNING)
    {
        int found = 0;
        const WifiScanStatus st = wifi_drv_scan_status(&found);
        if (st == WIFI_DRV_SCAN_DONE)
            collect_scan(found);
        else if (st != WIFI_DRV_SCAN_RUNNING)
        {
            wifi_drv_scan_end(state == NET_OFF);
            scan_state = NET_SCAN_FAILED;
            scan_rev++;
            if (scan_report)
                Console_Print(MSG_ERR, "WIFI scan failed");
            scan_report = false;
        }
    }
    else if (scan_wanted && state != NET_CONNECTING)
    {
        scan_wanted = false;
        start_scan();
    }
}

void net_init(void)
{
    state = NET_OFF;
    candidate_count = 0;
    order_count = 0;
    current = -1;
    result_count = 0;
    scan_state = NET_SCAN_NONE;
    scan_wanted = scan_report = false;
}

bool net_start_list(const NetCandidate *list, uint8_t count)
{
    candidate_count = 0;
    for (uint8_t i = 0; list && i < count && candidate_count < NET_NETWORKS; i++)
    {
        if (!list[i].ssid || !list[i].ssid[0])
            continue;
        Candidate &c = candidates[candidate_count++];
        strncpy(c.ssid, list[i].ssid, sizeof(c.ssid) - 1);
        c.ssid[sizeof(c.ssid) - 1] = '\0';
        strncpy(c.pass, list[i].pass ? list[i].pass : "", sizeof(c.pass) - 1);
        c.pass[sizeof(c.pass) - 1] = '\0';
    }
    if (candidate_count == 0)
        return false;
    if (state == NET_CONNECTED || state == NET_CONNECTING)
        wifi_drv_stop();
    select_network();
    return true;
}

bool net_start(const char *ssid, const char *pass)
{
    const NetCandidate one = {ssid, pass};
    return net_start_list(&one, 1);
}

void net_stop(void)
{
    if (state == NET_OFF)
        return;
    enter(NET_OFF);
    current = -1;
    wifi_drv_stop();
    if (scan_state == NET_SCAN_RUNNING)
        scan_state = NET_SCAN_FAILED;
    Console_Print(MSG_LOG, "WIFI off");
}

const char *net_ssid(void)
{
    return (state == NET_CONNECTED || state == NET_CONNECTING) && current >= 0 ? candidates[current].ssid : "";
}

void net_update(void)
{
    const uint32_t now = millis();
    update_scan();

    switch (state)
    {
    case NET_SCANNING:
        if (scan_state == NET_SCAN_DONE)
        {
            order_from_scan();
            if (order_count == 0)
            {
                Console_Print(MSG_ERR, "WIFI: no known network in range, retry in %u s",
                              static_cast<unsigned>(NET_RETRY_MS / 1000));
                enter(NET_RETRY);
            }
            else
                try_candidate(order[0]);
        }
        else if (scan_state == NET_SCAN_FAILED)
            enter(NET_RETRY);
        break;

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
            // Motivo del ESP32 (antes de parar la radio, que lo borra).
            char why[72];
            snprintf(why, sizeof(why), "%s%s (reason %u)", st == WIFI_DRV_FAILED ? "" : "timeout, ",
                     wifi_drv_fail_reason(), static_cast<unsigned>(wifi_drv_fail_code()));
            wifi_drv_stop();
            if (++order_pos < order_count)
            {
                Console_Print(MSG_ERR, "WIFI \"%s\": %s, trying the next one", net_ssid(), why);
                try_candidate(order[order_pos]);
            }
            else
            {
                Console_Print(MSG_ERR, "WIFI \"%s\": %s, retry in %u s", net_ssid(), why,
                              static_cast<unsigned>(NET_RETRY_MS / 1000));
                enter(NET_RETRY);
            }
        }
        break;
    }

    case NET_CONNECTED:
        if (wifi_drv_status() != WIFI_DRV_CONNECTED)
        {
            Console_Print(MSG_ERR, "WIFI connection lost, reconnecting");
            // El driver reintenta solo esta red; si no vuelve a tiempo, se
            // busca de nuevo la mejor.
            order[0] = static_cast<uint8_t>(current);
            order_count = 1;
            order_pos = 0;
            enter(NET_CONNECTING);
        }
        else
        {
            web_dashboard_update();
            telnet_update();
        }
        break;

    case NET_RETRY:
        if (now - since >= NET_RETRY_MS)
            select_network();
        break;

    default:
        break;
    }
}

bool net_scan(bool report)
{
    if (scan_state == NET_SCAN_RUNNING)
    {
        scan_report = scan_report || report;
        return true; // ya hay una en curso: sus resultados sirven
    }
    scan_report = report;
    if (state == NET_CONNECTING)
    {
        scan_wanted = true; // al terminar el intento
        return true;
    }
    return start_scan();
}

NetScanState net_scan_state(void)
{
    return scan_wanted ? NET_SCAN_RUNNING : scan_state;
}

uint8_t net_scan_count(void)
{
    return result_count;
}

const NetScanEntry *net_scan_entry(uint8_t i)
{
    return i < result_count ? &results[i] : nullptr;
}

uint32_t net_scan_revision(void)
{
    return scan_rev;
}

void net_set_scan_listener(void (*listener)(void))
{
    scan_listener = listener;
}

NetState net_state(void)
{
    return state;
}

const char *net_state_name(NetState s)
{
    return s <= NET_SCANNING ? STATE_NAMES[s] : "?";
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

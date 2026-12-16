#include "domain_wifi.h"

#include <string.h>

#include "config/machine_config.h"
#include "lib/utils/utils.h"
#include "modules/console/console.h"
#include "modules/net/net.h"
#include "modules/net/telnet_console.h"
#include "modules/persistence/persistence.h"

static_assert(CONFIG_WIFI_SSID_LEN == NET_SSID_MAX + 1, "CONFIG_WIFI_SSID_LEN debe coincidir con NET_SSID_MAX");
static_assert(CONFIG_WIFI_NETWORKS == NET_NETWORKS, "una red conocida de la configuración por cada una de net");
static_assert(CONFIG_WIFI_PASS_LEN - 1 <= NET_PASS_MAX, "la clave guardada debe caber en net");

static bool unsaved = false;

static WifiConfig &cfg(void)
{
    return machine_config_edit()->wifi;
}

// Texto ASCII imprimible de longitud min..max.
static bool valid_text(const char *text, size_t min, size_t max)
{
    const size_t len = strlen(text);
    if (len < min || len > max)
        return false;
    for (const char *c = text; *c; c++)
        if (*c < 32 || *c > 126)
            return false;
    return true;
}

static bool known(const char *ssid)
{
    const WifiConfig &w = machine_config_get()->wifi;
    for (uint8_t i = 0; i < CONFIG_WIFI_NETWORKS; i++)
        if (wifi_config_ssid(w, i)[0] && strcmp(wifi_config_ssid(w, i), ssid) == 0)
            return true;
    return false;
}

// Lista de la última búsqueda (aviso de net al terminar una pedida por consola).
static void print_scan(void)
{
    const uint8_t n = net_scan_count();
    Console_Print(MSG_OUT, "WIFI scan: %u networks (* known, > in use)", static_cast<unsigned>(n));
    for (uint8_t i = 0; i < n; i++)
    {
        const NetScanEntry *e = net_scan_entry(i);
        const char mark = strcmp(e->ssid, net_ssid()) == 0 && net_state() == NET_CONNECTED ? '>'
                          : known(e->ssid)                                                  ? '*'
                                                                                             : ' ';
        Console_Print(MSG_OUT, "WIFI %c %4ld dBm %s\"%s\"", mark, static_cast<long>(e->rssi), e->open ? "open " : "",
                      e->ssid);
    }
}

static void print_status(void)
{
    const WifiConfig &w = machine_config_get()->wifi;
    char ip[16] = "-";
    char mac[18];
    net_ip(ip, sizeof(ip));
    net_mac(mac, sizeof(mac));
    Console_Print(MSG_OUT, "WIFI STATE=%s SSID=\"%s\" AUTO=%u%s", net_state_name(net_state()), net_ssid(),
                  static_cast<unsigned>(w.autostart), unsaved ? " UNSAVED" : "");
    Console_Print(MSG_OUT, "WIFI IP=%s RSSI=%ld MAC=%s", ip[0] ? ip : "-", static_cast<long>(net_rssi()), mac);
    for (uint8_t i = 0; i < CONFIG_WIFI_NETWORKS; i++)
        if (wifi_config_ssid(w, i)[0])
            Console_Print(MSG_OUT, "WIFI %u SSID=\"%s\" PASS=%s", static_cast<unsigned>(i), wifi_config_ssid(w, i),
                          wifi_config_pass(w, i)[0] ? "set" : "none");
    if (net_state() == NET_CONNECTED)
        Console_Print(MSG_OUT, "WIFI dashboard http://%s/", ip);
    if (!telnet_enabled())
        Console_Print(MSG_OUT, "WIFI telnet disabled (SET CONSOLE 0 PASS \"...\")");
    else if (net_state() == NET_CONNECTED)
        Console_Print(MSG_OUT, "WIFI telnet %s port %u", ip, static_cast<unsigned>(TELNET_PORT));
}

static void handle_set(const Event &evt)
{
    const uint8_t n = evt.id;
    if (n >= CONFIG_WIFI_NETWORKS)
    {
        Console_Print(MSG_ERR, "WIFI: network 0..%u", static_cast<unsigned>(CONFIG_WIFI_NETWORKS - 1));
        return;
    }
    switch (evt.param)
    {
    case PARAM_SSID:
        if (!valid_text(evt.val_string, 0, NET_SSID_MAX))
        {
            Console_Print(MSG_ERR, "WIFI: SSID must be 0..%u ASCII characters (\"\" = delete)",
                          static_cast<unsigned>(NET_SSID_MAX));
            return;
        }
        utils_strcopy_safe(wifi_config_ssid(cfg(), n), evt.val_string, CONFIG_WIFI_SSID_LEN);
        if (!evt.val_string[0])
            wifi_config_pass(cfg(), n)[0] = '\0'; // red borrada: sin clave
        unsaved = true;
        if (evt.val_string[0])
            Console_Print(MSG_OUT, "WIFI %u SSID=\"%s\"", static_cast<unsigned>(n), wifi_config_ssid(cfg(), n));
        else
            Console_Print(MSG_OUT, "WIFI %u deleted", static_cast<unsigned>(n));
        break;
    case PARAM_PASS:
        if (evt.val_string[0] && !valid_text(evt.val_string, NET_PASS_MIN, CONFIG_WIFI_PASS_LEN - 1))
        {
            Console_Print(MSG_ERR, "WIFI: password must be %u..%u ASCII characters (\"\" = open network)",
                          static_cast<unsigned>(NET_PASS_MIN), static_cast<unsigned>(CONFIG_WIFI_PASS_LEN - 1));
            return;
        }
        utils_strcopy_safe(wifi_config_pass(cfg(), n), evt.val_string, CONFIG_WIFI_PASS_LEN);
        unsaved = true;
        Console_Print(MSG_OUT, "WIFI %u PASS %s", static_cast<unsigned>(n),
                      wifi_config_pass(cfg(), n)[0] ? "set" : "cleared (open network)");
        break;
    case PARAM_SCAN:
        if (net_scan(true))
            Console_Print(MSG_OUT, "WIFI scanning...");
        else
            Console_Print(MSG_ERR, "WIFI: scan could not start");
        break;
    case PARAM_STATE:
        Console_Print(MSG_ERR, "WIFI: STATE is read-only (use START / STOP)");
        break;
    default:
        Console_Print(MSG_ERR, "Usage: SET WIFI <0..3> SSID \"network\" | PASS \"password\" | SET WIFI 0 SCAN 1");
        break;
    }
}

// Conecta a la mejor de las redes conocidas.
static bool connect_known(void)
{
    const WifiConfig &w = machine_config_get()->wifi;
    NetCandidate list[CONFIG_WIFI_NETWORKS];
    for (uint8_t i = 0; i < CONFIG_WIFI_NETWORKS; i++)
        list[i] = {wifi_config_ssid(w, i), wifi_config_pass(w, i)};
    return net_start_list(list, CONFIG_WIFI_NETWORKS);
}

// Encendido o apagado al arrancar: se guarda al momento (también desde el
// menú Ajustes > WiFi), junto con lo demás de WiFi que estuviera sin guardar.
static void set_autostart(uint8_t on)
{
    if (cfg().autostart == on)
        return;
    cfg().autostart = on;
    if (machine_config_save())
        unsaved = false;
    else
        unsaved = true;
}

void machine_wifi_handle(const Event &evt)
{
    switch (evt.type)
    {
    case EVT_SET:
        handle_set(evt);
        break;
    case EVT_GET:
        print_status();
        break;
    case EVT_START:
        if (!connect_known())
        {
            Console_Print(MSG_ERR, "WIFI: set a network first (SET WIFI 0 SSID \"...\")");
            return;
        }
        set_autostart(1);
        break;
    case EVT_STOP:
        net_stop();
        set_autostart(0);
        break;
    case EVT_SAVE:
        machine_config_mark_dirty();
        if (machine_config_save())
            unsaved = false;
        break;
    default:
        Console_Print(MSG_ERR, "WIFI: command not supported");
        break;
    }
}

static bool wifi_get(uint8_t id, ParamType param, int32_t *out)
{
    if (id >= CONFIG_WIFI_NETWORKS)
        return false;
    switch (param)
    {
    case PARAM_STATE:
        *out = static_cast<int32_t>(net_state());
        return true;
    default:
        return false;
    }
}

static const DomainOps WIFI_OPS = {machine_wifi_handle, wifi_get, nullptr};

const DomainOps *domain_wifi_ops(void)
{
    return &WIFI_OPS;
}

void domain_wifi_init(void)
{
    unsaved = false;
    net_init();
    net_set_scan_listener(print_scan);
    WifiConfig &w = cfg();
    for (uint8_t i = 0; i < CONFIG_WIFI_NETWORKS; i++)
    {
        wifi_config_ssid(w, i)[CONFIG_WIFI_SSID_LEN - 1] = '\0';
        wifi_config_pass(w, i)[CONFIG_WIFI_PASS_LEN - 1] = '\0';
    }
    if (w.autostart)
        connect_known();
}

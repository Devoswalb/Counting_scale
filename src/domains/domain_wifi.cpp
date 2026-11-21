#include "domain_wifi.h"

#include <string.h>

#include "config/machine_config.h"
#include "lib/utils/utils.h"
#include "modules/console/console.h"
#include "modules/net/net.h"
#include "modules/net/telnet_console.h"
#include "modules/persistence/persistence.h"

static_assert(CONFIG_WIFI_SSID_LEN == NET_SSID_MAX + 1, "CONFIG_WIFI_SSID_LEN debe coincidir con NET_SSID_MAX");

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

static void print_status(void)
{
    const WifiConfig &w = machine_config_get()->wifi;
    char ip[16] = "-";
    char mac[18];
    net_ip(ip, sizeof(ip));
    net_mac(mac, sizeof(mac));
    Console_Print(MSG_OUT, "WIFI STATE=%s SSID=\"%s\" PASS=%s AUTO=%u%s", net_state_name(net_state()), w.ssid,
                  w.pass[0] ? "set" : "none", static_cast<unsigned>(w.autostart), unsaved ? " UNSAVED" : "");
    Console_Print(MSG_OUT, "WIFI IP=%s RSSI=%ld MAC=%s", ip[0] ? ip : "-", static_cast<long>(net_rssi()), mac);
    if (net_state() == NET_CONNECTED)
        Console_Print(MSG_OUT, "WIFI dashboard http://%s/", ip);
    if (!telnet_enabled())
        Console_Print(MSG_OUT, "WIFI telnet disabled (SET CONSOLE 0 PASS \"...\")");
    else if (net_state() == NET_CONNECTED)
        Console_Print(MSG_OUT, "WIFI telnet %s port %u", ip, static_cast<unsigned>(TELNET_PORT));
}

static void handle_set(const Event &evt)
{
    switch (evt.param)
    {
    case PARAM_SSID:
        if (!valid_text(evt.val_string, 1, NET_SSID_MAX))
        {
            Console_Print(MSG_ERR, "WIFI: SSID must be 1..%u ASCII characters", static_cast<unsigned>(NET_SSID_MAX));
            return;
        }
        utils_strcopy_safe(cfg().ssid, evt.val_string, sizeof(cfg().ssid));
        unsaved = true;
        Console_Print(MSG_OUT, "WIFI SSID=\"%s\"", cfg().ssid);
        break;
    case PARAM_PASS:
        if (evt.val_string[0] && !valid_text(evt.val_string, NET_PASS_MIN, CONFIG_WIFI_PASS_LEN - 1))
        {
            Console_Print(MSG_ERR, "WIFI: password must be %u..%u ASCII characters (\"\" = open network)",
                          static_cast<unsigned>(NET_PASS_MIN), static_cast<unsigned>(CONFIG_WIFI_PASS_LEN - 1));
            return;
        }
        utils_strcopy_safe(cfg().pass, evt.val_string, sizeof(cfg().pass));
        unsaved = true;
        Console_Print(MSG_OUT, "WIFI PASS %s", cfg().pass[0] ? "set" : "cleared (open network)");
        break;
    case PARAM_STATE:
        Console_Print(MSG_ERR, "WIFI: STATE is read-only (use START / STOP)");
        break;
    default:
        Console_Print(MSG_ERR, "Usage: SET WIFI 0 SSID \"network\" | PASS \"password\"");
        break;
    }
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
        if (!net_start(cfg().ssid, cfg().pass))
        {
            Console_Print(MSG_ERR, "WIFI: set the network first (SET WIFI 0 SSID \"...\")");
            return;
        }
        if (!cfg().autostart)
        {
            cfg().autostart = 1;
            unsaved = true;
        }
        break;
    case EVT_STOP:
        net_stop();
        if (cfg().autostart)
        {
            cfg().autostart = 0;
            unsaved = true;
        }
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
    if (id != 0)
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
    WifiConfig &w = cfg();
    w.ssid[sizeof(w.ssid) - 1] = '\0';
    w.pass[sizeof(w.pass) - 1] = '\0';
    if (w.autostart && w.ssid[0])
        net_start(w.ssid, w.pass);
}

#include "settings_page.h"

#include <Arduino.h>
#include <stdio.h>
#include "page_format.h"
#include "menu_format.h"
#include "core/fsm/machine.h"
#include "modules/net/console_session.h"
#include "modules/net/net.h"
#include "modules/net/telnet_console.h"

void format_uptime(uint32_t seconds, char *out, size_t size)
{
    if (seconds < 3600UL)
        snprintf(out, size, "%lum%02lus", static_cast<unsigned long>(seconds / 60),
                 static_cast<unsigned long>(seconds % 60));
    else if (seconds < 86400UL)
        snprintf(out, size, "%luh%02lum", static_cast<unsigned long>(seconds / 3600),
                 static_cast<unsigned long>((seconds / 60) % 60));
    else
        snprintf(out, size, "%lud%02luh", static_cast<unsigned long>(seconds / 86400),
                 static_cast<unsigned long>((seconds / 3600) % 24));
}

// Líneas 1 y 2: la red, y debajo la señal y el telnet (sin red, el tiempo
// encendido).
static void network_lines(MenuView *view)
{
    char ip[16];
    const NetState net = net_state();
    if (net == NET_CONNECTED && net_ip(ip, sizeof(ip)))
        page_line(view->lines[1], "IP %s", ip);
    else if (net == NET_CONNECTING)
        page_line(view->lines[1], "WiFi conectando");
    else if (net == NET_SCANNING)
        page_line(view->lines[1], "WiFi buscando red");
    else if (net == NET_RETRY)
        page_line(view->lines[1], "WiFi reintentando");
    else
        page_line(view->lines[1], "WiFi apagada");

    if (net == NET_CONNECTED)
    {
        char signal[MENU_LINE_LEN];
        snprintf(signal, sizeof(signal), "Senal %lddBm", static_cast<long>(net_rssi()));
        const char *telnet = !telnet_enabled() ? "Tel:off" : (session_authenticated() ? "Tel:si" : "Tel:no");
        menu_format_left_right(view->lines[2], MENU_LINE_LEN, PAGE_WIDTH, signal, telnet);
    }
    else
    {
        char uptime[12];
        format_uptime(static_cast<uint32_t>(millis() / 1000UL), uptime, sizeof(uptime));
        page_line(view->lines[2], "Activo %s", uptime);
    }
}

void settings_page_render(const char *const *labels, unsigned count, int selected, MenuView *view)
{
    page_begin(view);

    char clock[8] = "";
    int32_t hour = 0, minute = 0;
    if (machine_get_param(DOMAIN_CLOCK, 0, PARAM_HOUR, &hour) &&
        machine_get_param(DOMAIN_CLOCK, 0, PARAM_MINUTE, &minute))
        snprintf(clock, sizeof(clock), "%02ld:%02ld", static_cast<long>(hour), static_cast<long>(minute));
    page_title(view, "AJUSTES", clock);

    const MachineState st = machine_get_state();
    if (st == MS_FAULT)
    {
        page_line(view->lines[1], "Fallo: %s", machine_fault_name(machine_get_fault()));
        page_line(view->lines[2], "Corregir y rearmar");
    }
    else if (st == MS_ESTOP)
    {
        page_line(view->lines[1], "Parada emergencia");
        page_line(view->lines[2], "Liberar y rearmar");
    }
    else
    {
        network_lines(view);
    }

    page_actions(view, labels, count, selected);
}

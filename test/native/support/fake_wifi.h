#pragma once

#include <string>
#include "drivers/wifi/wifi_driver.h"

// Doble del driver WiFi y del servidor web: la conexión avanza a mano.
void fake_wifi_reset();
void fake_wifi_set_status(WifiDrvStatus status); // tras wifi_drv_begin
unsigned fake_wifi_begins();
unsigned fake_wifi_stops();
const std::string &fake_wifi_ssid();
const std::string &fake_wifi_pass();

// Búsqueda: las redes que "se ven" (SSID y dBm). La búsqueda pedida queda en
// curso hasta fake_wifi_finish_scan().
void fake_wifi_add_network(const char *ssid, int rssi, bool open = false);
void fake_wifi_finish_scan(bool ok = true);
unsigned fake_wifi_scans();
bool fake_wifi_radio_on();

unsigned fake_web_starts();
unsigned fake_web_stops();
unsigned fake_web_updates();

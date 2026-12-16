#pragma once

#include <stdint.h>
#include "menu.h"

// Redes WiFi disponibles (función WiFi de la página AJUSTES): de mejor a peor
// señal, tres por pantalla.
//
//   REDES WIFI         5      línea 0: título y redes halladas ("buscando")
//   >Taller           -48dB   > en uso, * conocida (guardada)
//   *Planta           -67dB
//    Vecino_5G        -81dB
//
// Girar desplaza la lista; pulsar busca de nuevo; pulsación larga vuelve.

typedef struct
{
    const char *ssid;
    int32_t rssi; // dBm
    char mark;    // '>' en uso, '*' conocida, ' ' otra
} WifiRow;

#define WIFI_PAGE_ROWS 3

// `first`: primera fila mostrada (se limita al final de la lista).
void wifi_page_format(bool scanning, bool failed, const WifiRow *rows, unsigned count, unsigned first,
                      MenuView *view);

#pragma once

#include <stdint.h>
#include "menu.h"

// WiFi (función WiFi de la página AJUSTES): encender o apagar y las redes
// disponibles, de mejor a peor señal, dos por pantalla.
//
//   REDES WIFI         5      línea 0: título y redes halladas ("buscando",
//   >Taller           -48dB            "apagado")
//   *Planta           -67dB   > en uso, * conocida (guardada)
//    Apagar  Buscar           línea 3: funciones (Encender si está apagado)
//
// Girar desplaza la lista; pulsar pasa a elegir función (girar la cambia,
// pulsar la ejecuta); pulsación larga vuelve.

typedef struct
{
    const char *ssid;
    int32_t rssi; // dBm
    char mark;    // '>' en uso, '*' conocida, ' ' otra
} WifiRow;

#define WIFI_PAGE_ROWS 2

// `first`: primera fila mostrada (se limita al final de la lista).
// `on`: WiFi encendido. `labels`/`selected`: funciones (selected -1: ninguna).
void wifi_page_format(bool on, bool scanning, bool failed, const WifiRow *rows, unsigned count, unsigned first,
                      const char *const *labels, unsigned label_count, int selected, MenuView *view);

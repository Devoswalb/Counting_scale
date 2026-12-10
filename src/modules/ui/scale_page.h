#pragma once

#include <stdint.h>
#include "menu.h"

// Página BALANZA del dashboard: el peso en grandes con el formato 2000.000 g
// (la OLED lo dibuja con la letra más grande que quepa; la LCD, en texto) y
// las funciones en pantalla en la última línea.
//
//   BALANZA     ESTABLE      línea 0: título y estado de la lectura
//   2000.000 g               número grande (OLED) / línea 1 (LCD)
//    Tara     Ajustes        línea 3: funciones; la elegida va entre corchetes
//
// Solo compone la vista a partir de los datos: quien la llama lee la balanza.

#define SCALE_PAGE_WIDTH 20

typedef enum : uint8_t
{
    SCALE_PAGE_READING,    // lectura normal
    SCALE_PAGE_DETECTING,  // buscando el HX711 al arrancar
    SCALE_PAGE_NO_DATA,    // el HX711 dejó de dar conversiones
    SCALE_PAGE_SATURATED,  // ADC saturado: sobrecarga o célula mal conectada
    SCALE_PAGE_WIRING      // señal DOUT/SCK del HX711 mal cableada
} ScalePageStatus;

typedef struct
{
    ScalePageStatus status;
    long net_mg;     // peso neto en miligramos
    bool stable;
    bool simulated;
    bool over;       // por encima de la capacidad
} ScalePageData;

// `labels` / `count`: funciones de la página; `selected` la elegida con el
// encoder (-1 si no se está eligiendo).
void scale_page_format(const ScalePageData &data, const char *const *labels, unsigned count, int selected,
                       MenuView *view);

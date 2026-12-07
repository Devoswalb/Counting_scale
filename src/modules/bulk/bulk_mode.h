#pragma once

#include <stdint.h>

#include "lib/weigh_core/bulk.h"

// Modo conteo a granel: une weigh::BulkCounter con la balanza, el zumbador y
// la consola. Para piezas pequeñas y uniformes (etiquetas sueltas).
//
// Señales: tara y muestra tomada, dos pitidos; muestra ampliada, uno corto;
// objetivo alcanzado, dos agudos; muestra rechazada, uno grave.
//
// No convive con el muestreo en curso ni con el conteo de paquetes: empezar
// uno de los otros modos para el granel, y el granel no empieza durante un
// muestreo (hay que terminarlo o cancelarlo).

enum class BulkTake : uint8_t
{
    OK,
    NOT_STABLE,  // esperar a que la lectura esté estable
    NOT_WAITING, // no se está esperando la muestra
    BAD_COUNT,
    TOO_LIGHT    // la pieza pesa menos que el ruido de la balanza
};

void bulk_init(void); // tras scale_init y persistence_init
void bulk_apply_config(void);

bool bulk_start(void); // false durante un muestreo
void bulk_stop(void);
bool bulk_tare(void);  // con la bandeja vacía, al empezar

// Muestra: piezas que marca el operario y toma de la lectura estable.
void bulk_entry_step(int32_t delta);
uint16_t bulk_entry(void);
void bulk_set_entry(uint16_t n);
BulkTake bulk_take_sample(uint16_t n);

const weigh::BulkCounter &bulk_counter(void);
bool bulk_screen_wanted(void); // granel en marcha
uint32_t bulk_revision(void);  // cambia con cada evento (refresca la pantalla)

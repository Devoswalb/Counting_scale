#pragma once

#include <stdint.h>

#include "lib/weigh_core/packer.h"

// Modo conteo de paquetes: une weigh::PackCounter con la balanza, el zumbador,
// la consola y el registro de campo.
//
// Señales: conforme, dos pitidos agudos; faltan / sobran, uno grave largo;
// dudoso, tres medios; peso no válido, uno muy grave; verificación pedida,
// tres pitidos; fallo de verificación, alarma.

void packing_init(void); // tras scale_init y domain_sample_init
void packing_apply_config(void);

bool packing_start(void);    // false si no hay un muestreo terminado
void packing_stop(void);
bool packing_tare_bag(void); // tara con la bolsa vacía (esperando bolsa o sin paquete)

// Verificación: número que marca el operario y respuesta.
void packing_entry_step(int32_t delta);
uint16_t packing_entry(void);
bool packing_submit(uint16_t k_real);

const weigh::PackCounter &packing_counter(void);
bool packing_screen_wanted(void); // conteo en marcha
uint32_t packing_revision(void);  // cambia con cada evento (refresca la pantalla)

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

bool packing_start(void);    // false si no hay un muestreo terminado o falta responder el lote
// `interrupted`: lo para otro modo (muestreo, granel), no el operario con Fin.
void packing_stop(bool interrupted = false);
bool packing_tare_bag(void); // tara con la bolsa vacía (esperando bolsa o sin paquete)

// Verificación: número que marca el operario y respuesta.
void packing_entry_step(int32_t delta);
uint16_t packing_entry(void);
bool packing_submit(uint16_t k_real);

// Lote: al parar un conteo con paquetes queda la pregunta "¿guardar el lote?"
// hasta que se responda (pantalla o SET PACK 0 LOT <n> | -1).
#define PACK_LOT_MAX 9999
bool packing_lot_pending(void);
uint16_t packing_lot_entry(void);        // número propuesto (último + 1)
void packing_lot_step(int32_t delta);
bool packing_lot_repeated(void);         // ya hay un lote con ese número
bool packing_lot_has_clock(void);        // el conteo tiene fecha y hora
uint16_t packing_lot_packages(void);
float packing_lot_mean_g(void);
// lot ≥ 0: guarda con ese número; < 0: no guarda. false si no hay pregunta.
bool packing_lot_answer(int32_t lot);

// Conteo abierto o lote sin responder: no se puede apagar.
bool packing_busy(void);

const weigh::PackCounter &packing_counter(void);
uint32_t packing_revision(void);  // cambia con cada evento (refresca la pantalla)

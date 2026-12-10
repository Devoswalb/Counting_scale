#pragma once

#include <stdint.h>
#include "lib/weigh_core/session.h"

// Modo muestreo en el equipo: une la balanza (modules/scale), la sesión del
// núcleo (weigh::SamplingSession), el zumbador y la consola.
//
// - Cada lectura estable de la balanza llega a la sesión.
// - Cada pieza contada da un pitido corto; una pregunta (pieza doble o fuera de
//   rango), dos pitidos graves; las primeras piezas incoherentes, uno largo.
// - El objetivo, los riesgos y la variación de las bolsas salen de la
//   configuración guardada (sección "smp").

void sampling_init(void); // tras persistence_init y scale_init

bool sampling_start(void);               // descarta la muestra anterior
weigh::FinishResult sampling_finish(void);
void sampling_cancel(void);
bool sampling_decide(bool accept);       // respuesta a la pregunta pendiente

// Aplica a la sesión los valores actuales de machine_config_get()->sample.
void sampling_apply_config(void);

const weigh::SamplingSession &sampling_session(void);

// Cambia con cada evento del muestreo (pieza, pregunta, fin, aviso): la página
// CONTEO se redibuja.
uint32_t sampling_revision(void);

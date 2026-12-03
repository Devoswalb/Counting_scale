#pragma once

#include <stdint.h>

// Balanza: lee la fuente de muestras, aplica tara y factor, y detecta las
// lecturas estables (weigh::StabilityDetector).
//
// Fuente actual: SIMULADOR (scale_sim). El HX711 todavía no está montado; su
// driver se añadirá en la fase 1 sin cambiar esta interfaz. En el simulador,
// el peso sobre el plato se cambia con scale_sim_add_mg (SET SCALE 0 ADD <mg>).
//
// Nada bloquea: scale_update() procesa como mucho las muestras pendientes.

typedef void (*ScaleStableListener)(float grams);

void scale_init(void);
void scale_update(void);

// Tara: la lectura actual pasa a ser 0. Reinicia la detección de estabilidad.
void scale_tare(void);

float scale_net_g(void);        // última lectura neta
bool scale_is_stable(void);
float scale_stable_g(void);     // valor de la última meseta
bool scale_is_simulated(void);

// Avisa una vez por meseta (al volverse estable la lectura).
void scale_set_stable_listener(ScaleStableListener listener);

// Simulador: suma (o resta) peso sobre el plato. Devuelve false sin simulador.
bool scale_sim_add_mg(int32_t mg);
int32_t scale_sim_load_mg(void);

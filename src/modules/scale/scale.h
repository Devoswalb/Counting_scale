#pragma once

#include <stdint.h>

#include "lib/weigh_core/calibration.h"

// Balanza: lee el HX711 (o el simulador), aplica calibración y tara, y detecta
// las lecturas estables (weigh::StabilityDetector).
//
// Arranque:
//   1. Durante 1,5 s busca el HX711 (PIN_HX711_DOUT/SCK). Si no responde, usa
//      el SIMULADOR y lo avisa por consola; en el simulador el peso se cambia
//      con scale_sim_add_mg (SET SCALE 0 ADD <mg>).
//   2. Mide el ritmo de conversión (10 u 80 por segundo, según el pin RATE del
//      módulo) y ajusta la detección de lecturas estables.
//   3. Cero al encender: la primera lectura estable pasa a ser el cero si está
//      a menos de 200 g del cero calibrado (sin calibrar, siempre).
//
// Fallos del HX711 (SCALE_ERR_*): sin conversiones durante 1 s, entrada
// saturada (célula sobrecargada o mal conectada) o cableado de la señal roto
// (tras leer, DOUT no sube: DOUT unido a SCK o a GND, mal contacto en la
// protoboard; sin esta comprobación se vería un peso fijo, con ADC -1 o 0).
// Mientras dura el fallo no hay lecturas estables. Se recupera solo al volver
// las lecturas buenas.
//
// Nada bloquea: scale_update() lee como mucho una conversión por llamada.

enum ScaleSource : uint8_t
{
    SCALE_DETECTING, // buscando el HX711
    SCALE_HX711,
    SCALE_SIM
};

enum ScaleError : uint8_t
{
    SCALE_ERR_NONE,
    SCALE_ERR_NO_DATA,   // el HX711 dejó de dar conversiones
    SCALE_ERR_SATURATED, // ADC en un extremo: sobrecarga o célula mal conectada
    SCALE_ERR_WIRING     // DOUT no sube tras leer: señal DOUT/SCK mal cableada
};

enum ScaleCalStatus : uint8_t
{
    SCALE_CAL_OK,
    SCALE_CAL_NOT_STABLE,     // esperar a que la lectura esté estable
    SCALE_CAL_MASS_RANGE,     // masa fuera de 50..2000 g
    SCALE_CAL_TOO_LITTLE,     // la lectura apenas cambió con la masa
    SCALE_CAL_FACTOR_RANGE,   // factor resultante absurdo: revisar la célula
    SCALE_CAL_NO_SCALE        // balanza todavía buscando el HX711 o con fallo
};

typedef void (*ScaleStableListener)(float grams);

constexpr float SCALE_CAPACITY_G = 2000.0f;

void scale_init(void); // tras persistence_init: lee la calibración guardada
void scale_update(void);

// Tara: la lectura actual pasa a ser 0. Reinicia la detección de estabilidad.
void scale_tare(void);

float scale_net_g(void);        // última lectura neta
bool scale_is_stable(void);
float scale_stable_g(void);     // valor de la última meseta
bool scale_is_simulated(void);
ScaleSource scale_source(void);
ScaleError scale_error(void);
int32_t scale_raw(void);        // última lectura del ADC, en cuentas
float scale_rate(void);         // conversiones por segundo medidas (0 = aún no)
// Tiempo que tardó en estabilizarse la última meseta, desde que la lectura se
// movió (ms, hasta 65535).
uint16_t scale_last_settle_ms(void);

// Calibración con una masa conocida sobre la bandeja tarada en vacío. Si sale
// bien, la tara pasa a ser el cero calibrado. La configuración no se guarda
// hasta SAVE SCALE 0.
ScaleCalStatus scale_calibrate(float known_g);
void scale_set_counts_per_g(float counts_per_g); // restaurar un factor conocido
const weigh::ScaleCalibration &scale_calibration(void);
bool scale_is_calibrated(void);

// Avisa una vez por meseta (al volverse estable la lectura). Hasta 3 oyentes
// (muestreo y conteo de paquetes); false si no caben más.
bool scale_add_stable_listener(ScaleStableListener listener);

// Simulador: suma (o resta) peso sobre el plato. Devuelve false sin simulador.
bool scale_sim_add_mg(int32_t mg);
int32_t scale_sim_load_mg(void);

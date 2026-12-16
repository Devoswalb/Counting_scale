#pragma once

#include <stdint.h>

#include "lib/field_log/recorder.h"

// Registro de campo en la flash (LittleFS, partición de datos de 128 KB).
//
// El muestreo llama a las funciones field_log_* y el registro escribe las filas
// (lib/field_log). El dashboard web las descarga como CSV (/datos/*.csv) y el
// dominio LOG las cuenta y las borra.
//
// Si LittleFS no se puede montar (ni formatear), el equipo funciona igual sin
// registro y lo avisa por consola.

bool field_log_init(void); // monta LittleFS y recupera el número de sesión
bool field_log_ready(void);

void field_log_session_begin(void);
void field_log_session_end(const weigh::SamplingSession &s, bool abandoned);
bool field_log_session_open(void);
uint16_t field_log_session_id(void);

// Un evento del muestreo y el salto que lo produjo.
void field_log_event(weigh::SampleEvent event, float weight_g);
// Respuesta a una pregunta (SUSPECT_DOUBLE / SUSPECT_RANGE).
// `settle_ms`: el de la lectura que provocó la pregunta.
void field_log_resolved(weigh::SampleEvent kind, weigh::Decision decision, float weight_g, uint16_t settle_ms);

// Una pesada del conteo de paquetes (con la sesión del último muestreo).
void field_log_package(const weigh::Weighing &w);

// Resumen de un conteo de paquetes (tabla lotes). false si no se pudo guardar.
bool field_log_lot(const flog::LotSummary &s);
uint16_t field_log_last_lot(void);       // 0 si no hay
bool field_log_lot_exists(uint16_t lot);

// nullptr si no hay registro.
flog::FieldRecorder *field_log_recorder(void);

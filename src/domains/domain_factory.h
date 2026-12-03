#pragma once

#include "core/model/domain_types.h"

// Restablecimiento de fábrica (comando FACTORY, solo por consola).
//
//   FACTORY            toda la configuración guardada vuelve a sus valores por defecto
//   FACTORY <DOMAIN>   solo la de un dominio: CUSTOM, OUT, SENSOR, MOTOR,
//                      CONSOLE, SPLASH, RECIPE (las cuatro recetas), WIFI o
//                      COUNTER (entradas asignadas)
//
// Hay que repetir el mismo comando antes de FACTORY_CONFIRM_MS para confirmar.
// Al confirmar: paro seguro de todos los dominios, escritura de los valores por
// defecto y reinicio del ESP32 (cada módulo arranca limpio). Si la escritura
// falla no se reinicia. La hora del RTC no se toca.
//
// La FSM lo rechaza en RUNNING y lo admite en IDLE, FAULT y E-STOP.

#define FACTORY_CONFIRM_MS 10000

void domain_factory_request(DomainType domain); // DOMAIN_SYSTEM = todo

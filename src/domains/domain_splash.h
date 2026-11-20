#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio SPLASH: pantalla inicial de la LCD (solo por consola).
//
//   GET SPLASH 0                   líneas y tiempo
//   GET SPLASH 0 LINE1|LINE2|TIME  un solo valor
//   SET SPLASH 0 LINE1 "texto"     línea 1 (0..20 caracteres ASCII; "" la deja vacía)
//   SET SPLASH 0 LINE2 "texto"     línea 2
//   SET SPLASH 0 TIME <ms>         duración 0..10000 ms (0 = sin pantalla inicial)
//
// No hay SAVE: cada SET se guarda en la NVS al momento y se aplica en el
// siguiente arranque. Permitido también en FAULT y E-STOP: no mueve nada.

// Aplica la configuración guardada (llamar tras persistence_init y antes de ui_init).
void domain_splash_init(void);

const DomainOps *domain_splash_ops(void);

void machine_splash_handle(const Event &evt);

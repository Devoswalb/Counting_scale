#pragma once

#include "core/fsm/machine.h"

// Interfaz local: LCD + encoder + pulsador.
// Recibe las teclas como eventos del dominio MENU y redibuja la pantalla.

void ui_init(void);
void ui_update(void);

const DomainOps *ui_ops(void);

#pragma once

#include "core/model/domain_types.h"

// Ayuda del lenguaje de comandos por la consola (comando HELP).
//
// Los comandos, los ids y los rangos de cada parámetro se leen de la tabla de
// capacidades (la misma que usa el validador), así que la ayuda no puede
// desincronizarse de lo que se acepta. Los ejemplos se escriben a mano en
// command_help.cpp.
//
// DOMAIN_SYSTEM imprime el resumen general (HELP); cualquier otro dominio, su
// detalle (HELP <DOMAIN>). Todo se imprime como respuesta (MSG_OUT).
void command_help_print(DomainType domain);

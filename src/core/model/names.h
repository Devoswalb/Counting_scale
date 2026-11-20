#pragma once

#include "core/model/domain_types.h"
#include "core/model/param_types.h"
#include "core/model/event_types.h"

// Nombres para mostrar (coinciden con las palabras del lenguaje de comandos).
const char *domain_toString(DomainType domain);
const char *param_toString(ParamType param);
// Palabra del comando (SET, GET...) o nullptr si el evento no es un comando.
const char *command_toString(EventType type);

#pragma once

#include <stdint.h>

#include "core/model/event_types.h"
#include "core/model/param_types.h"

// Bits independientes del ancho de `unsigned` en la plataforma.
#define BIT32(x) (static_cast<uint32_t>(1) << (x)) // comandos (supported_cmds_mask)
#define BIT64(x) (static_cast<uint64_t>(1) << (x)) // parámetros (supported_params_mask)

// Un bit por evento (uint32_t) y por parámetro (uint64_t).
static_assert(EVT_COUNT <= 32, "Demasiados EventType para supported_cmds_mask (uint32_t)");
static_assert(PARAM_COUNT < 64, "Demasiados ParamType para supported_params_mask (uint64_t)");

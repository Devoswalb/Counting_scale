#pragma once

#include <stdint.h>

#include "core/model/event_types.h"
#include "core/model/param_types.h"

// Bit de 32 bits independiente del ancho de `unsigned` en la plataforma.
#define BIT32(x) (static_cast<uint32_t>(1) << (x))

// Las máscaras de capacidades son uint32_t: un bit por evento y por parámetro.
static_assert(EVT_COUNT <= 32, "Demasiados EventType para supported_cmds_mask (uint32_t)");
static_assert(PARAM_COUNT <= 32, "Demasiados ParamType para supported_params_mask (uint32_t)");

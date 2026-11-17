#pragma once

#include "core/model/token_types.h"
#include "command_limits.h"

#include <stdint.h>
#include <stdbool.h>

uint8_t classify_tokens(
    char raw_tokens[][COMMAND_TOKEN_BUFFER_SIZE],
    int token_count,
    Token *out_tokens,
    const bool *quoted = nullptr);

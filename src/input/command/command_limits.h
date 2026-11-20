#pragma once

#include <stdint.h>

constexpr uint8_t COMMAND_MAX_LINE_LENGTH = 127;
constexpr uint8_t COMMAND_MAX_TOKENS = 8;
constexpr uint8_t COMMAND_TOKEN_BUFFER_SIZE = 48; // un token: hasta 47 caracteres (texto: 40)

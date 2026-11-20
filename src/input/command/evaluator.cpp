#include <stdint.h>
#include <string.h>
#include "evaluator.h"
#include "core/model/event_types.h"
#include "core/model/token_types.h"
static bool evaluate_target(const Token *tokens, Event *out)
{
    if (tokens[1].type != TOKEN_DOMAIN || tokens[2].type != TOKEN_NUMBER)
        return false;

    const int32_t id = tokens[2].number;
    if (id < 0 || id > UINT8_MAX)
        return false;

    out->domain = tokens[1].domain;
    out->id = static_cast<uint8_t>(id);
    return true;
}

bool evaluate_command(Token *tokens, int token_count, Event *out)
{
    if (!tokens || !out || token_count < 1)
        return false;

    memset(out, 0, sizeof(Event));

    // El primer token siempre debe ser CMD
    if (tokens[0].type != TOKEN_CMD)
        return false;

    out->type = tokens[0].cmd;

    switch (token_count)
    {
    case 1: // START | STOP | RESET | GET | HELP  -> comandos globales
        out->domain = DOMAIN_SYSTEM;
        return true;

    case 2: // HELP MOTOR: el único comando que lleva dominio sin id
        if (out->type != EVT_HELP || tokens[1].type != TOKEN_DOMAIN)
            return false;
        out->domain = tokens[1].domain;
        return true;

    case 3: // START LED 0
        return evaluate_target(tokens, out);

    case 4:
        if (!evaluate_target(tokens, out) ||
            (tokens[3].type != TOKEN_NUMBER &&
             tokens[3].type != TOKEN_STRING))
            return false;

        if (tokens[3].type == TOKEN_NUMBER)
            out->value = tokens[3].number;
        else
            strncpy(out->val_string, tokens[3].val_string, sizeof(out->val_string));

        return true;

    case 5:
        if (!evaluate_target(tokens, out) ||
            tokens[3].type != TOKEN_PARAM ||
            tokens[4].type != TOKEN_NUMBER)
            return false;

        out->param = tokens[3].param;
        out->value = tokens[4].number;
        return true;

    default:
        return false;
    }
}

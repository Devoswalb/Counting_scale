#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "evaluator.h"
#include "core/model/event_types.h"
#include "core/model/token_types.h"
// Último token: número o texto. Un número se guarda también como texto, para
// los parámetros de texto (SET SPLASH 0 LINE1 2026 equivale a "2026").
static bool evaluate_value(const Token &token, Event *out)
{
    if (token.type == TOKEN_NUMBER)
    {
        out->value = token.number;
        snprintf(out->val_string, sizeof(out->val_string), "%ld", static_cast<long>(token.number));
        return true;
    }
    if (token.type == TOKEN_STRING)
    {
        strncpy(out->val_string, token.val_string, sizeof(out->val_string) - 1);
        out->val_string[sizeof(out->val_string) - 1] = '\0';
        return true;
    }
    return false;
}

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
    case 1: // START | STOP | RESET | GET | HELP | FACTORY  -> comandos globales
        out->domain = DOMAIN_SYSTEM;
        return true;

    case 2: // HELP SENSOR | FACTORY SENSOR: dominio sin id
        if ((out->type != EVT_HELP && out->type != EVT_FACTORY) || tokens[1].type != TOKEN_DOMAIN)
            return false;
        out->domain = tokens[1].domain;
        return true;

    case 3: // START LED 0
        return evaluate_target(tokens, out);

    case 4: // SAVE CUSTOM 0 "texto"
        return evaluate_target(tokens, out) && evaluate_value(tokens[3], out);

    case 5: // SET LED 0 TIME 500 | SET SPLASH 0 LINE1 "texto"
        if (!evaluate_target(tokens, out) || tokens[3].type != TOKEN_PARAM)
            return false;
        out->param = tokens[3].param;
        return evaluate_value(tokens[4], out);

    case 6: // SET RECIPE 0 STEP 3 "texto": número en value y texto en val_string
        if (!evaluate_target(tokens, out) || tokens[3].type != TOKEN_PARAM ||
            tokens[4].type != TOKEN_NUMBER || !evaluate_value(tokens[5], out))
            return false;
        out->param = tokens[3].param;
        out->value = tokens[4].number;
        return true;

    default:
        return false;
    }
}

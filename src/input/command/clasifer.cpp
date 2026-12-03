#include <string.h>

#include "lib/utils/utils.h"
#include "clasifer.h"
#include "core/model/token_types.h"
#include "core/model/domain_types.h"
#include "core/model/param_types.h"
#include "core/model/names.h"

static bool classify_text(const char *text, size_t length, Token *out)
{
    if (length >= sizeof(out->val_string))
        return false;

    out->type = TOKEN_STRING;
    memcpy(out->val_string, text, length + 1);
    return true;
}

// Palabras reservadas: comandos, dominios y parámetros. Salen de las mismas
// tablas de nombres que usa la consola para imprimir (core/model/names), así
// lo que se escribe y lo que se muestra no pueden desincronizarse.
// Las palabras no se repiten entre grupos, así que el orden no importa.
static bool classify_keyword(const char *word, Token *out)
{
    for (int e = EVT_UNKNOW + 1; e < EVT_COUNT; e++)
    {
        const char *name = command_toString(static_cast<EventType>(e));
        if (name && strcmp(word, name) == 0)
        {
            out->type = TOKEN_CMD;
            out->cmd = static_cast<EventType>(e);
            return true;
        }
    }

    for (int d = DOMAIN_UNKNOW + 1; d < DOMAIN_COUNT; d++)
    {
        if (d == DOMAIN_MENU) // solo recibe teclas: no se escribe
            continue;
        if (strcmp(word, domain_toString(static_cast<DomainType>(d))) == 0)
        {
            out->type = TOKEN_DOMAIN;
            out->domain = static_cast<DomainType>(d);
            return true;
        }
    }

    for (int p = PARAM_UNKNOW + 1; p < PARAM_COUNT; p++)
    {
        if (strcmp(word, param_toString(static_cast<ParamType>(p))) == 0)
        {
            out->type = TOKEN_PARAM;
            out->param = static_cast<ParamType>(p);
            return true;
        }
    }
    return false;
}

uint8_t classify_tokens(
    char raw_tokens[][COMMAND_TOKEN_BUFFER_SIZE],
    int token_count,
    Token *out_tokens,
    const bool *quoted)
{
    if (token_count < 0 || token_count > COMMAND_MAX_TOKENS)
        return 1;
    if (token_count == 0)
        return 0;
    if (!raw_tokens || !out_tokens)
        return 1;

    uint8_t errCount = 0;
    for (int i = 0; i < token_count; i++)
    {
        out_tokens[i] = {};
        const char *text = raw_tokens[i];
        const char *end = static_cast<const char *>(memchr(text, '\0', COMMAND_TOKEN_BUFFER_SIZE));
        if (!end)
        {
            errCount++;
            continue;
        }
        const size_t length = end - text;
        if (quoted && quoted[i])
        {
            if (!classify_text(text, length, &out_tokens[i]))
                errCount++;
            continue;
        }

        // Normalizar solo para reconocer palabras reservadas, sin alterar el texto.
        char word[COMMAND_TOKEN_BUFFER_SIZE];
        memcpy(word, text, length + 1);
        utils_to_uppercase(word);

        if (classify_keyword(word, &out_tokens[i]))
            continue;

        if (utils_is_numeric(word))
        {
            int32_t number;
            if (utils_parse_int32(word, &number))
            {
                out_tokens[i].type = TOKEN_NUMBER;
                out_tokens[i].number = number;
            }
            else
            {
                out_tokens[i].type = TOKEN_UNKNOWN;
                errCount++;
            }
        }
        else if (!classify_text(text, length, &out_tokens[i])) // texto libre sin comillas
        {
            errCount++;
        }
    }

    return errCount;
}

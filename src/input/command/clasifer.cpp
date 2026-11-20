#include <string.h>

#include "lib/utils/utils.h"
#include "clasifer.h"
#include "core/model/token_types.h"
#include "core/model/domain_types.h"
#include "core/model/param_types.h"



static bool classify_text(const char *text, size_t length, Token *out)
{
    if (length >= sizeof(out->val_string))
        return false;

    out->type = TOKEN_STRING;
    memcpy(out->val_string, text, length + 1);
    return true;
}

// Campos del reloj: YEAR, MONTH, DAY, HOUR, MINUTE, SECOND.
static bool classify_clock_param(const char *word, Token *out)
{
    static const struct
    {
        const char *name;
        ParamType param;
    } CLOCK_PARAMS[] = {
        {"YEAR", PARAM_YEAR}, {"MONTH", PARAM_MONTH}, {"DAY", PARAM_DAY},
        {"HOUR", PARAM_HOUR}, {"MINUTE", PARAM_MINUTE}, {"SECOND", PARAM_SECOND},
    };

    for (const auto &entry : CLOCK_PARAMS)
    {
        if (strcmp(word, entry.name) == 0)
        {
            out->type = TOKEN_PARAM;
            out->param = entry.param;
            return true;
        }
    }
    return false;
}

// Parámetros de sensores: VALUE, COUNT, LOW, HIGH.
static bool classify_sensor_param(const char *word, Token *out)
{
    static const struct
    {
        const char *name;
        ParamType param;
    } SENSOR_PARAMS[] = {
        {"VALUE", PARAM_VALUE}, {"COUNT", PARAM_COUNTER}, {"LOW", PARAM_LOW}, {"HIGH", PARAM_HIGH},
    };

    for (const auto &entry : SENSOR_PARAMS)
    {
        if (strcmp(word, entry.name) == 0)
        {
            out->type = TOKEN_PARAM;
            out->param = entry.param;
            return true;
        }
    }
    return false;
}

// Parámetros de motores: ACCEL, POS, MOVE, RUN, HOME, ORIGIN (SPEED ya existía).
static bool classify_motor_param(const char *word, Token *out)
{
    static const struct
    {
        const char *name;
        ParamType param;
    } MOTOR_PARAMS[] = {
        {"ACCEL", PARAM_ACCEL}, {"POS", PARAM_POS}, {"MOVE", PARAM_MOVE},
        {"RUN", PARAM_RUN}, {"HOME", PARAM_HOME}, {"ORIGIN", PARAM_ORIGIN},
    };

    for (const auto &entry : MOTOR_PARAMS)
    {
        if (strcmp(word, entry.name) == 0)
        {
            out->type = TOKEN_PARAM;
            out->param = entry.param;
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

        // COMMAND
        if (strcmp(word, "SET") == 0)
        {
            out_tokens[i].type = TOKEN_CMD;
            out_tokens[i].cmd = EVT_SET;
        }
        else if (strcmp(word, "GET") == 0)
        {
            out_tokens[i].type = TOKEN_CMD;
            out_tokens[i].cmd = EVT_GET;
        }
        else if (strcmp(word, "START") == 0)
        {
            out_tokens[i].type = TOKEN_CMD;
            out_tokens[i].cmd = EVT_START;
        }
        else if (strcmp(word, "STOP") == 0)
        {
            out_tokens[i].type = TOKEN_CMD;
            out_tokens[i].cmd = EVT_STOP;
        }
        else if (strcmp(word, "SAVE") == 0)
        {
            out_tokens[i].type = TOKEN_CMD;
            out_tokens[i].cmd = EVT_SAVE;
        }
        else if (strcmp(word, "RESET") == 0)
        {
            out_tokens[i].type = TOKEN_CMD;
            out_tokens[i].cmd = EVT_RESET;
        }
        else if (strcmp(word, "HELP") == 0)
        {
            out_tokens[i].type = TOKEN_CMD;
            out_tokens[i].cmd = EVT_HELP;
        }
        else if (strcmp(word, "FACTORY") == 0)
        {
            out_tokens[i].type = TOKEN_CMD;
            out_tokens[i].cmd = EVT_FACTORY;
        }

        // DOMAIN
        else if (strcmp(word, "LED") == 0)
        {
            out_tokens[i].type = TOKEN_DOMAIN;
            out_tokens[i].domain = DOMAIN_LED;
        }
        else if (strcmp(word, "MOTOR") == 0)
        {
            out_tokens[i].type = TOKEN_DOMAIN;
            out_tokens[i].domain = DOMAIN_MOTOR;
        }
        else if (strcmp(word, "SENSOR") == 0)
        {
            out_tokens[i].type = TOKEN_DOMAIN;
            out_tokens[i].domain = DOMAIN_SENSOR;
        }
        else if (strcmp(word, "CUSTOM") == 0)
        {
            out_tokens[i].type = TOKEN_DOMAIN;
            out_tokens[i].domain = DOMAIN_CUSTOM;
        }
        else if (strcmp(word, "SYSTEM") == 0)
        {
            out_tokens[i].type = TOKEN_DOMAIN;
            out_tokens[i].domain = DOMAIN_SYSTEM;
        }
        else if (strcmp(word, "CLOCK") == 0)
        {
            out_tokens[i].type = TOKEN_DOMAIN;
            out_tokens[i].domain = DOMAIN_CLOCK;
        }
        else if (strcmp(word, "OUT") == 0)
        {
            out_tokens[i].type = TOKEN_DOMAIN;
            out_tokens[i].domain = DOMAIN_OUTPUT;
        }
        else if (strcmp(word, "CONSOLE") == 0)
        {
            out_tokens[i].type = TOKEN_DOMAIN;
            out_tokens[i].domain = DOMAIN_CONSOLE;
        }
        else if (strcmp(word, "SPLASH") == 0)
        {
            out_tokens[i].type = TOKEN_DOMAIN;
            out_tokens[i].domain = DOMAIN_SPLASH;
        }
        else if (strcmp(word, "LEVEL") == 0)
        {
            out_tokens[i].type = TOKEN_PARAM;
            out_tokens[i].param = PARAM_LEVEL;
        }
        else if (strcmp(word, "LINE1") == 0)
        {
            out_tokens[i].type = TOKEN_PARAM;
            out_tokens[i].param = PARAM_LINE1;
        }
        else if (strcmp(word, "LINE2") == 0)
        {
            out_tokens[i].type = TOKEN_PARAM;
            out_tokens[i].param = PARAM_LINE2;
        }
        else if (strcmp(word, "PULSE") == 0)
        {
            out_tokens[i].type = TOKEN_PARAM;
            out_tokens[i].param = PARAM_PULSE;
        }
        else if (classify_sensor_param(word, &out_tokens[i]))
        {
        }
        else if (classify_motor_param(word, &out_tokens[i]))
        {
        }

        // PARAM
        else if (strcmp(word, "STATE") == 0)
        {
            out_tokens[i].type = TOKEN_PARAM;
            out_tokens[i].param = PARAM_STATE;
        }
        else if (strcmp(word, "SPEED") == 0)
        {
            out_tokens[i].type = TOKEN_PARAM;
            out_tokens[i].param = PARAM_SPEED;
        }
        else if (strcmp(word, "DUTY") == 0)
        {
            out_tokens[i].type = TOKEN_PARAM;
            out_tokens[i].param = PARAM_DUTY;
        }
        else if (strcmp(word, "TIME") == 0)
        {
            out_tokens[i].type = TOKEN_PARAM;
            out_tokens[i].param = PARAM_TIME;
        }
        else if (classify_clock_param(word, &out_tokens[i]))
        {
        }

        // NUMBER
        else if (utils_is_numeric(word))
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
        else
        {
            if (!classify_text(text, length, &out_tokens[i]))
                errCount++;
        }

    }

    return errCount;
}

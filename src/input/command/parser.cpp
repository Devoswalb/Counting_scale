#include "parser.h"
#include "modules/console/console.h"
#include "lib/utils/utils.h"
#include "core/event/event_queue.h"
#include "core/model/token_types.h"
#include "clasifer.h"
#include "input/command/evaluator.h"
#include "core/model/semantic_validator.h"

static int tokenize(const char *line, char tokens[][COMMAND_TOKEN_BUFFER_SIZE], bool *quoted);

// --------------------------------------------
// Tokens → evento validado (sintaxis + semántica), sin encolar
// --------------------------------------------
static bool tokens_to_event(Token *typed, int token_count, Event *evt)
{
    if (!evaluate_command(typed, token_count, evt))
    {
        Console_Print(MSG_ERR, "Syntax error");
        return false;
    }

    Response response = validate_semantics(evt);
    if (response.type != RESP_OK)
    {
        Console_Print(MSG_ERR, "E %s", response.text);
        return false;
    }
    return true;
}

static bool push_event(Event &evt, EventSource source)
{
    evt.source = source;
    if (!eventQueue_push(evt))
    {
        Console_Print(MSG_ERR, "Event queue full: command dropped");
        return false;
    }

    Console_Print(MSG_DBG,
                  "OK evt pushed event=%s dom=%d id=%d param=%d value=%ld txt=%s",
                  enum_toString(evt.type, EventType_str, EVT_COUNT),
                  evt.domain,
                  evt.id,
                  evt.param,
                  static_cast<long>(evt.value),
                  evt.val_string);
    return true;
}

// --------------------------------------------
// API
// --------------------------------------------
bool parser_build_event(const char *line, Event *out)
{
    char tokens[COMMAND_MAX_TOKENS][COMMAND_TOKEN_BUFFER_SIZE];
    bool quoted[COMMAND_MAX_TOKENS];
    int token_count = tokenize(line, tokens, quoted);

    if (token_count <= 0)
        return false;

    // --- LEXER
    Token typed[COMMAND_MAX_TOKENS];
    uint8_t cntErrors = classify_tokens(tokens, token_count, typed, quoted);
    if (cntErrors > 0)
    {
        Console_Print(MSG_ERR, "%d format errors", cntErrors);
        return false;
    }
    Console_Print(MSG_DBG, "Lexer OK");

    return tokens_to_event(typed, token_count, out);
}

bool parser_submit_line(const char *line, EventSource source)
{
    Event evt;
    return parser_build_event(line, &evt) && push_event(evt, source);
}

void parser_parse_line(const char *line)
{
    parser_submit_line(line, EVT_SRC_SERIAL);
}

bool parser_process_tokens(Token *typed, int token_count, EventSource source)
{
    Event evt;
    return tokens_to_event(typed, token_count, &evt) && push_event(evt, source);
}

// --------------------------------------------
// Tokenizador acotado: ante cualquier error se rechaza la línea completa.
// --------------------------------------------
static int tokenize_error(const char *message)
{
    Console_Print(MSG_ERR, "%s", message);
    return -1;
}

static bool is_separator(char value)
{
    return value == ' ' || value == '\t';
}

static int tokenize(const char *line, char tokens[][COMMAND_TOKEN_BUFFER_SIZE], bool *quoted)
{
    if (!line)
        return tokenize_error("Null command line");

    // Acotar también a los llamadores que no pasan por la entrada serial.
    for (size_t i = 0; line[i] != '\0'; ++i)
    {
        if (i >= COMMAND_MAX_LINE_LENGTH)
            return tokenize_error("Line too long");
        const unsigned char value = static_cast<unsigned char>(line[i]);
        if ((value < 32 && value != '\t') || value == 127)
            return tokenize_error("Invalid control character");
    }

    int count = 0;
    const char *ptr = line;

    while (*ptr != '\0')
    {
        while (is_separator(*ptr))
            ptr++;

        if (*ptr == '\0')
            break;
        if (count >= COMMAND_MAX_TOKENS)
            return tokenize_error("Too many tokens");

        int len = 0;
        quoted[count] = *ptr == '"';
        if (quoted[count])
        {
            ptr++;
            while (*ptr != '"' && *ptr != '\0')
            {
                if (len >= COMMAND_TOKEN_BUFFER_SIZE - 1)
                    return tokenize_error("Token too long");
                tokens[count][len++] = *ptr++;
            }
            if (*ptr != '"')
                return tokenize_error("Unclosed quote");
            ptr++;
            if (*ptr != '\0' && !is_separator(*ptr))
                return tokenize_error("Expected separator after quote");
        }
        else
        {
            while (*ptr != '\0' && !is_separator(*ptr))
            {
                if (*ptr == '"')
                    return tokenize_error("Unexpected quote");
                if (len >= COMMAND_TOKEN_BUFFER_SIZE - 1)
                    return tokenize_error("Token too long");
                tokens[count][len++] = *ptr++;
            }
        }

        tokens[count][len] = '\0';
        count++;
    }

    return count;
}

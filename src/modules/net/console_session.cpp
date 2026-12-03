#include "console_session.h"

#include <string.h>

#include "input/command/command_limits.h"
#include "input/command/parser.h"
#include "modules/console/console.h"
#include "platform/transport/transport.h"

// Telnet: IAC WILL ECHO + IAC WILL SUPPRESS-GO-AHEAD → modo carácter con eco
// del servidor (el cliente no muestra lo que se teclea).
static const char TELNET_NEGOTIATION[] = "\xFF\xFB\x01\xFF\xFB\x03";

static const SessionIO *io = nullptr;
static const char *password = "";
static bool active = false;
static bool authenticated = false;
static uint8_t attempts = 0;
static uint32_t opened_at = 0;
static uint32_t last_activity = 0;

static char line[COMMAND_MAX_LINE_LENGTH + 1];
static uint8_t length = 0;
static bool overflow = false;
static bool after_cr = false;
static uint8_t iac = 0; // 0 normal, 1 tras IAC, 2 esperando la opción
static uint8_t esc = 0; // 0 normal, 1 tras ESC, 2 dentro de "ESC ["

static void send(const char *text)
{
    if (io && io->send)
        io->send(text);
}

static void finish(void)
{
    if (authenticated)
        Transport_SetMirror(nullptr);
    active = false;
    authenticated = false;
}

static void close_session(const char *reason)
{
    send(reason);
    finish();
    if (io && io->close)
        io->close();
}

static void process_line(void)
{
    line[length] = '\0';
    send("\r\n");

    if (!authenticated)
    {
        if (strcmp(line, password) == 0)
        {
            authenticated = true;
            Console_Print(MSG_LOG, "TELNET login");
            send("Welcome. Type HELP.\r\n");
            Transport_SetMirror(io->send); // desde aquí, el cliente ve la consola
            Console_RequestPrompt();
            return;
        }
        attempts++;
        Console_Print(MSG_ERR, "TELNET wrong password (%u/%u)", static_cast<unsigned>(attempts),
                      static_cast<unsigned>(SESSION_MAX_ATTEMPTS));
        if (attempts >= SESSION_MAX_ATTEMPTS)
            close_session("Too many attempts\r\n");
        else
            send("Wrong password\r\nPassword: ");
        return;
    }

    Console_RequestPrompt();
    if (overflow)
        Console_Print(MSG_ERR, "Line too long");
    else if (length > 0)
        parser_submit_line(line, EVT_SRC_NET);
}

void session_open(const SessionIO *session_io, const char *pass, uint32_t now)
{
    io = session_io;
    password = pass ? pass : "";
    active = true;
    authenticated = false;
    attempts = 0;
    opened_at = last_activity = now;
    length = 0;
    overflow = after_cr = false;
    iac = esc = 0;
    send(TELNET_NEGOTIATION);
    send("\r\nFirmware console\r\nPassword: ");
}

void session_feed(uint8_t byte, uint32_t now)
{
    if (!active)
        return;
    last_activity = now;

    // Negociación telnet: IAC <cmd> [<opción>]
    if (iac == 1)
    {
        iac = (byte >= 251 && byte <= 254) ? 2 : 0;
        return;
    }
    if (iac == 2)
    {
        iac = 0;
        return;
    }
    if (byte == 255)
    {
        iac = 1;
        return;
    }

    // Secuencias ANSI de las flechas y otras teclas: se ignoran.
    if (esc == 1)
    {
        esc = (byte == '[') ? 2 : 0;
        return;
    }
    if (esc == 2)
    {
        if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || byte == '~')
            esc = 0;
        return;
    }
    if (byte == 27)
    {
        esc = 1;
        return;
    }

    // Fin de línea: CR, CR LF, CR NUL o LF suelto.
    if (byte == '\r' || byte == '\n' || byte == 0)
    {
        const bool part_of_cr = after_cr && (byte == '\n' || byte == 0);
        after_cr = byte == '\r';
        if (part_of_cr || byte == 0)
            return;
        process_line();
        length = 0;
        overflow = false;
        return;
    }
    after_cr = false;

    if (byte == 8 || byte == 127) // borrar
    {
        if (length > 0)
        {
            length--;
            if (authenticated)
                send("\b \b");
        }
        return;
    }
    if (byte < 32 || byte > 126)
        return; // otros controles

    if (length >= COMMAND_MAX_LINE_LENGTH)
    {
        overflow = true;
        return;
    }
    line[length++] = static_cast<char>(byte);
    if (authenticated) // la contraseña no se muestra
    {
        const char echo[2] = {static_cast<char>(byte), '\0'};
        send(echo);
    }
}

void session_tick(uint32_t now)
{
    if (!active)
        return;
    if (!authenticated && now - opened_at >= SESSION_LOGIN_TIMEOUT_MS)
        close_session("\r\nLogin timeout\r\n");
    else if (authenticated && now - last_activity >= SESSION_IDLE_TIMEOUT_MS)
        close_session("\r\nSession closed (idle)\r\n");
}

void session_end(void)
{
    if (active)
        Console_Print(MSG_LOG, "TELNET client disconnected");
    finish();
}

bool session_active(void)
{
    return active;
}

bool session_authenticated(void)
{
    return authenticated;
}

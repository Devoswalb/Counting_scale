#include "telnet_console.h"

#include <WiFi.h>
#include <string.h>

#include "console_session.h"
#include "modules/console/console.h"

static WiFiServer server(TELNET_PORT);
static WiFiClient client;
static char password[33] = "";
static bool network_up = false;
static bool listening = false;

static void client_send(const char *text)
{
    if (client.connected())
        client.write(reinterpret_cast<const uint8_t *>(text), strlen(text));
}

static void client_close(void)
{
    client.stop();
}

static const SessionIO IO = {client_send, client_close};

static void drop_session(void)
{
    if (session_active())
        session_end();
    client.stop();
}

void telnet_set_password(const char *pass)
{
    strncpy(password, pass ? pass : "", sizeof(password) - 1);
    password[sizeof(password) - 1] = '\0';
    if (!password[0])
        drop_session(); // sin contraseña no hay consola por red
}

bool telnet_enabled(void)
{
    return password[0] != '\0';
}

void telnet_start(void)
{
    network_up = true;
}

void telnet_stop(void)
{
    network_up = false;
    drop_session();
    if (listening)
    {
        server.end();
        listening = false;
    }
}

void telnet_update(void)
{
    // Escuchar solo con red y contraseña.
    const bool want = network_up && telnet_enabled();
    if (want && !listening)
    {
        server.begin();
        server.setNoDelay(true);
        listening = true;
    }
    else if (!want && listening)
    {
        drop_session();
        server.end();
        listening = false;
    }
    if (!listening)
        return;

    WiFiClient incoming = server.accept();
    if (incoming)
    {
        if (session_active() && client.connected())
        {
            incoming.print("Console busy\r\n");
            incoming.stop();
        }
        else
        {
            client = incoming;
            Console_Print(MSG_LOG, "TELNET client %s connected", client.remoteIP().toString().c_str());
            session_open(&IO, password, millis());
        }
    }

    if (!session_active())
        return;
    if (!client.connected())
    {
        session_end();
        client.stop();
        return;
    }
    while (client.available() && session_active())
        session_feed(static_cast<uint8_t>(client.read()), millis());
    session_tick(millis());
}

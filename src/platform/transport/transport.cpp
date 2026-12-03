#include "transport.h"

#include <Arduino.h>
#include <stdarg.h>

static TransportMirror mirror = nullptr;

void Transport_SetMirror(TransportMirror m)
{
    mirror = m;
}

void Transport_Send(const char *format, ...)
{
    char buffer[128];

    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    Transport_Writeln(buffer);
}

void Transport_Writeln(const char* msg)
{
    for (const char *c = msg; *c; c++)
        Serial.write(*c);

    Serial.write('\r');
    Serial.write('\n');

    if (mirror)
    {
        mirror(msg);
        mirror("\r\n");
    }
}

void Transport_Write(const char* msg)
{
    Serial.print(msg);
    if (mirror)
        mirror(msg);
}

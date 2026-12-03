#include "console.h"
#include "platform/transport/transport.h"
#include <stdarg.h>
#include <stdio.h>

static ConsoleLevel g_level = CONSOLE_DEFAULT_LEVEL;
static bool g_promptPending = true;
static bool g_promptShown = false;
static uint32_t g_counts[MSG_FORCE + 1];

static const char *const LEVEL_NAMES[CONSOLE_LEVEL_COUNT] = {"SILENT", "QUIET", "LOG", "DEBUG"};

void Console_SetLevel(ConsoleLevel level)
{
    if (level < CONSOLE_LEVEL_COUNT)
        g_level = level;
}

ConsoleLevel Console_GetLevel(void)
{
    return g_level;
}

const char *Console_LevelName(ConsoleLevel level)
{
    return level < CONSOLE_LEVEL_COUNT ? LEVEL_NAMES[level] : "?";
}

static const char *messagePrefix(MessageType type)
{
    switch (type)
    {
    case MSG_LOG:
        return "[LOG] ";
    case MSG_DBG:
        return "[DBG] ";
    case MSG_ERR:
        return "[ERR] ";
    case MSG_FORCE:
        return "[FRC] ";
    default:
        return "";
    }
}

// Nivel mínimo de consola para que se imprima cada tipo de mensaje.
static bool shouldPrint(MessageType type)
{
    switch (type)
    {
    case MSG_OUT:
    case MSG_FORCE:
        return true;
    case MSG_ERR:
        return g_level >= CONSOLE_QUIET;
    case MSG_LOG:
        return g_level >= CONSOLE_LOG;
    case MSG_DBG:
        return g_level >= CONSOLE_DEBUG;
    default:
        return false;
    }
}

uint32_t Console_MessageCount(MessageType type)
{
    return type <= MSG_FORCE ? g_counts[type] : 0;
}

void Console_Print(MessageType type, const char *format, ...)
{
    if (type <= MSG_FORCE)
        g_counts[type]++;
    if (!shouldPrint(type))
        return;

    char buffer[128];
    char finalBuffer[160]; // espacio extra para prefijo

    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    snprintf(finalBuffer, sizeof(finalBuffer), "%s%s", messagePrefix(type), buffer);

    // Un mensaje impreso tras el prompt lo desplaza: volver a mostrarlo.
    if (g_promptShown)
    {
        Transport_Writeln("");
        g_promptShown = false;
        g_promptPending = true;
    }

    Transport_Writeln(finalBuffer);
}

void Console_RequestPrompt(void)
{
    g_promptPending = true;
    g_promptShown = false;
}

void Console_Update(void)
{
    if (g_promptPending)
    {
        Transport_Write(">> ");
        g_promptPending = false;
        g_promptShown = true;
    }
}

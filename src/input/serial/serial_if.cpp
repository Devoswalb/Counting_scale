#include <Arduino.h>
#include "input/serial/serial_if.h"
#include "input/command/parser.h"
#include "input/command/command_limits.h"
#include "core/fsm/machine.h"
#include "modules/console/console.h"
#include "core/model/key_types.h"

#define SERIAL_BAUDRATE 115200
#define SERIAL_TX_BUFFER 2048

/* ===== Buffer interno ===== */

static char rxBuffer[COMMAND_MAX_LINE_LENGTH + 1];
static uint8_t rxIndex = 0;
static bool rxDiscarding = false;
Console_status g_consoleStatus = CONS_BUSY;

/* ===== Prototipos privados ===== */

static AnsiState ansiState = ANSI_IDLE;
static uint8_t ansiValue = 0;

KeyCode ansi_decode(char c);

void serial_init(void)
{
  // Con buffer de TX, Serial.write() solo bloquea si se llena el buffer.
  Serial.setTxBufferSize(SERIAL_TX_BUFFER);
  Serial.begin(SERIAL_BAUDRATE);
  g_consoleStatus = CONS_BUSY;
  rxIndex = 0;
  rxDiscarding = false;
  ansiState = ANSI_IDLE;
  ansiValue = 0;
}

void serial_update(void)
{
  while (Serial.available())
  {
    const int received = Serial.read();
    if (received < 0)
      break;
    const char c = static_cast<char>(received);

    if (c == '\r' || c == '\n')
    {
      if (!rxDiscarding)
      {
        if (ansiState != ANSI_IDLE)
          Console_Print(MSG_ERR, "Interrupted ANSI sequence");
        else if (rxIndex > 0)
        {
          rxBuffer[rxIndex] = '\0';
          serial_writeln("");
          parser_parse_line(rxBuffer);
        }
      }
      rxIndex = 0;
      rxDiscarding = false;
      ansiState = ANSI_IDLE;
      ansiValue = 0;
      continue;
    }

    // Ni las teclas ni el borrado pueden rescatar el sufijo de una línea inválida.
    if (rxDiscarding)
      continue;

    const unsigned char value = static_cast<unsigned char>(c);
    if (value < 32 && c != '\t' && c != 8 && c != 27)
    {
      Console_Print(MSG_ERR, "Invalid control character");
      rxDiscarding = true;
      rxIndex = 0;
      continue;
    }

    const bool ansiByte = c == 27 || ansiState != ANSI_IDLE;
    KeyCode key = ansi_decode(c);
    if (ansiByte)
    {
      if (key != KEY_NONE)
      {
        Event ev = {};
        ev.type = EVT_KEY_PRESS;
        ev.value = key;
        eventQueue_push(ev);
      }
      continue;
    }

    if (c == 8 || c == 127)
    {
      if (rxIndex > 0)
      {
        rxIndex--;
        Serial.print("\b \b");
      }
      continue;
    }

    Serial.write(c);
    if (rxIndex < COMMAND_MAX_LINE_LENGTH)
      rxBuffer[rxIndex++] = c;
    else
    {
      Console_Print(MSG_ERR, "Line too long");
      rxDiscarding = true;
      rxIndex = 0;
    }
  }
}

void serial_write(const char *msg)
{
  Serial.print(msg);
}

void serial_writeln(const char *msg)
{
  Serial.println(msg);
}

void serial_drain_fsm(void)
{
  while (fsm_hasOutput())
  {
    Response r = fsm_getOutput();

    switch (r.type)
    {
    case RESP_OK:
      serial_writeln("ok");
      break;

    case RESP_ERROR:
      Console_Print(MSG_ERR, "%s", r.text);
      break;

    case RESP_FAULT:
      serial_write("SYSTEM FAULT - ");
      serial_writeln(r.text);
      break;

    case RESP_INFO:
      serial_writeln(r.text);
      break;
    default:
      break;
    }
  }

  if (g_consoleStatus == CONS_BUSY)
  {
    serial_write(">> ");
    g_consoleStatus = CONS_READY;
  }
}

void set_stateConsole(Console_status st)
{
  g_consoleStatus = st;
}

KeyCode ansi_decode(char c)
{
  if (c == 27)
  {
    ansiState = ANSI_ESC;
    ansiValue = 0;
    return KEY_NONE;
  }

  switch (ansiState)
  {

  case ANSI_IDLE:

    return KEY_NONE;

  case ANSI_ESC:

    if (c == '[')
    {
      ansiState = ANSI_BRACKET;
      return KEY_NONE;
    }

    if (c == 'O')
    {
      ansiState = ANSI_BRACKET;
      return KEY_NONE;
    }

    ansiState = ANSI_IDLE;
    return KEY_NONE;

  case ANSI_BRACKET:

    if (c >= '0' && c <= '9')
    {
      ansiValue = c - '0';
      ansiState = ANSI_NUMBER;
      return KEY_NONE;
    }

    if (c < '@' || c > '~')
    {
      ansiState = ANSI_IGNORE;
      return KEY_NONE;
    }

    ansiState = ANSI_IDLE;

    switch (c)
    {
    case 'A':
      return KEY_UP;
    case 'B':
      return KEY_DOWN;
    case 'C':
      return KEY_RIGHT;
    case 'D':
      return KEY_LEFT;
    case 'H':
      return KEY_HOME;
    case 'F':
      return KEY_END;
    }

    return KEY_NONE;

  case ANSI_NUMBER:

    if (c >= '0' && c <= '9')
    {
      const uint8_t digit = static_cast<uint8_t>(c - '0');
      if (ansiValue > (UINT8_MAX - digit) / 10)
        ansiState = ANSI_IGNORE;
      else
        ansiValue = static_cast<uint8_t>(ansiValue * 10 + digit);
      return KEY_NONE;
    }

    if (c == '~')
    {
      ansiState = ANSI_IDLE;

      switch (ansiValue)
      {
      case 3:
        return KEY_DELETE;
      case 15:
        return KEY_F5;
      case 17:
        return KEY_F6;
      case 18:
        return KEY_F7;
      case 19:
        return KEY_F8;
      case 20:
        return KEY_F9;
      case 21:
        return KEY_F10;
      case 23:
        return KEY_F11;
      case 24:
        return KEY_F12;
      }
    }

    ansiState = (c >= '@' && c <= '~') ? ANSI_IDLE : ANSI_IGNORE;
    return KEY_NONE;

  case ANSI_IGNORE:
    // Consumir parámetros/intermedios no soportados hasta su byte final.
    if (c >= '@' && c <= '~')
      ansiState = ANSI_IDLE;
    return KEY_NONE;
  }

  ansiState = ANSI_IDLE;
  return KEY_NONE;
}

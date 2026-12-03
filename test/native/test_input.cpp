#include <Arduino.h>
#include <string.h>
#include "support/test_checks.h"
#include "input/command/parser.h"
#include "input/serial/serial_if.h"
#include "core/event/event_queue.h"
#include "core/model/semantic_validator.h"

FakeSerial Serial;
static unsigned semantic_calls = 0;

int FakeSerial::available() const { return static_cast<int>(received.size() - read_index); }
int FakeSerial::read()
{
    return available() ? static_cast<unsigned char>(received[read_index++]) : -1;
}
void FakeSerial::write(char value) { sent += value; }
void FakeSerial::print(const char *text) { sent += text; }
void FakeSerial::println(const char *text) { sent += text; sent += "\r\n"; }
void FakeSerial::inject(const std::string &text) { received += text; }
void FakeSerial::reset() { received.clear(); sent.clear(); read_index = 0; }

// Dobles de dependencias ajenas al alcance de estas pruebas de entrada.
// No reproducen reglas de dominio: permiten comprobar si el parser las alcanza.
Response validate_semantics(Event *)
{
    ++semantic_calls;
    return {RESP_OK, ""};
}
void Console_RequestPrompt() {}

static void reset_input()
{
    eventQueue_init();
    reset_console_capture();
    semantic_calls = 0;
    Serial.reset();
    serial_init();
}

static void expect_text(const std::string &line, const char *expected)
{
    reset_input();
    parser_parse_line(line.c_str());
    Event event = {};
    check(eventQueue_pop(&event), line.c_str());
    check(event.type == EVT_SAVE && event.domain == DOMAIN_CUSTOM && event.id == 0,
          "destino del texto conservado");
    check(strcmp(event.val_string, expected) == 0, "texto conservado sin truncar ni normalizar");
    check(eventQueue_isEmpty() && semantic_calls == 1, "un único evento de texto");
    check(console_error_count() == 0, "texto válido sin errores");
}

static void expect_invalid(const std::string &line)
{
    reset_input();
    parser_parse_line(line.c_str());
    check(eventQueue_isEmpty(), line.c_str());
    check(semantic_calls == 0, "entrada inválida rechazada antes de semántica");
    check(console_error_count() == 1, "un diagnóstico por entrada inválida");
}

void test_parser_input()
{
    expect_text("save custom 0 \"OwEn Bq\"", "OwEn Bq");
    expect_text("SAVE CUSTOM 0 MiNombre", "MiNombre");
    expect_text("SAVE CUSTOM 0 \"STOP\"", "STOP");
    expect_text("SAVE CUSTOM 0 \"00123\"", "00123");
    expect_text("SAVE CUSTOM 0 \"\"", "");
    expect_text("SAVE CUSTOM 0 \"1234567890123456\"", "1234567890123456");
    expect_text("SAVE CUSTOM 0 \"12345678901234567890\"", "12345678901234567890"); // el dominio limita a 16
    expect_text("SAVE CUSTOM 0 \"" + std::string(40, 'x') + "\"", std::string(40, 'x').c_str()); // máximo: 40
    expect_text("\tSAVE\tCUSTOM\t0\t\"Mi Nombre\"\t", "Mi Nombre");
    expect_invalid("SAVE CUSTOM 0 \"sin cierre");
    expect_invalid("SAVE CUSTOM 0 \"" + std::string(41, 'x') + "\""); // más de 40 caracteres
    expect_invalid("SAVE CUSTOM 0 " + std::string(41, 'x'));            // también sin comillas
    expect_invalid("SAVE CUSTOM 0 \"Nombre\"sufijo");
    expect_invalid("SAVE CUSTOM 0 nom\"bre");
    expect_invalid(std::string("SAVE CUSTOM 0 nom") + char(1) + "bre");
    expect_invalid("SET OUT 0 TIME " + std::string(48, '0')); // token de más de 47 caracteres
    expect_invalid("START OUT 0 0 0 0 0 0 0");
    expect_invalid(std::string(128, ' ') + "START OUT 0");

    reset_input();
    parser_parse_line(nullptr);
    check(eventQueue_isEmpty(), "línea nula rechazada");
    check(console_error_count() == 1, "diagnóstico de línea nula");

    reset_input();
    parser_parse_line(" \t ");
    check(eventQueue_isEmpty() && console_error_count() == 0, "línea vacía sin evento ni error");

    reset_input();
    const std::string command = "start out 1";
    parser_parse_line((std::string(127 - command.size(), ' ') + command).c_str());
    Event event = {};
    check(eventQueue_pop(&event) && event.type == EVT_START && event.id == 1,
          "línea de 127 bytes admitida");
    check(eventQueue_isEmpty(), "línea límite produce un evento");

    reset_input();
    parser_parse_line(("SET OUT 0 TIME " + std::string(47, '0')).c_str());
    check(eventQueue_pop(&event) && event.value == 0, "token numérico de 47 bytes admitido");
}

static void feed(const std::string &text)
{
    Serial.inject(text);
    serial_update();
}

void test_serial_input()
{
    Event event = {};
    reset_input();
    feed("START OUT 0\r\nSTOP OUT 1\n");
    check(eventQueue_pop(&event) && event.type == EVT_START, "CRLF entrega primer comando");
    check(eventQueue_pop(&event) && event.type == EVT_STOP, "LF entrega segundo comando");
    check(eventQueue_isEmpty() && console_error_count() == 0, "sin duplicados por CRLF");

    reset_input();
    feed(std::string(128, 'x') + "START OUT 0\r\n");
    check(eventQueue_isEmpty(), "sufijo de línea desbordada no se ejecuta");
    check(console_error_count() == 1 && semantic_calls == 0, "desbordamiento informado una vez");
    feed("START OUT 1\n");
    check(eventQueue_pop(&event) && event.type == EVT_START && event.id == 1,
          "recepción recuperada en la siguiente línea");
    check(eventQueue_isEmpty(), "recuperación sin eventos adicionales");

    reset_input();
    feed(std::string(128, 'x') + "\x1b[A\bSTART OUT 0\n");
    check(eventQueue_isEmpty() && console_error_count() == 1,
          "flecha y borrado no abandonan el descarte por desbordamiento");

    reset_input();
    const std::string command = "START OUT 0";
    feed(std::string(127 - command.size(), ' ') + command + "\n");
    check(eventQueue_pop(&event) && event.type == EVT_START, "127 bytes admitidos por serial");
    check(console_error_count() == 0, "línea límite sin error serial");

    reset_input();
    feed("START OUT 9\b0\n");
    check(eventQueue_pop(&event) && event.id == 0, "borrado normal conserva edición");

    reset_input();
    feed("SAVE CUSTOM 0 \"[OwEn]\"\n");
    check(eventQueue_pop(&event) && strcmp(event.val_string, "[OwEn]") == 0,
          "corchete literal conservado");

    reset_input();
    feed("ST\x1b[AART OUT 0\n");
    check(eventQueue_pop(&event) && event.type == EVT_KEY_PRESS, "flecha produce tecla");
    check(eventQueue_pop(&event) && event.type == EVT_START,
          "flecha no borra el comando en edición");
    check(eventQueue_isEmpty(), "secuencia ANSI no añade texto ni eventos");

    reset_input();
    feed("ST\x1b[");
    check(eventQueue_isEmpty() && semantic_calls == 0, "ANSI parcial espera más bytes");
    feed("AART OUT 0\n");
    check(eventQueue_pop(&event) && event.type == EVT_KEY_PRESS, "flecha recibida en fragmentos");
    check(eventQueue_pop(&event) && event.type == EVT_START,
          "comando recibido en fragmentos conserva el prefijo");
    check(eventQueue_isEmpty() && console_error_count() == 0, "fragmentación sin eventos extra");

    reset_input();
    feed(std::string(128, 'x'));
    check(console_error_count() == 1 && eventQueue_isEmpty(), "desbordamiento en primer fragmento");
    feed("START OUT 0\n");
    check(eventQueue_isEmpty() && console_error_count() == 1,
          "descarte persiste entre llamadas a serial_update");

    reset_input();
    feed("\x1b[1;5A\n");
    check(eventQueue_isEmpty() && console_error_count() == 0,
          "secuencia ANSI no soportada se consume completa");
    check(Serial.output().find("1;5A") == std::string::npos,
          "bytes ANSI no se imprimen como texto");

    reset_input();
    feed("\x1b[259~\n");
    check(eventQueue_isEmpty(), "número ANSI excesivo no se convierte en DELETE");

    reset_input();
    feed("START OUT 0\x1b[3\nSTART OUT 1\n");
    check(eventQueue_pop(&event) && event.type == EVT_START && event.id == 1,
          "ANSI interrumpido invalida solo su línea");
    check(eventQueue_isEmpty() && console_error_count() == 1,
          "recuperación tras ANSI interrumpido");

    reset_input();
    feed(std::string("START OUT 0") + char(0) + "\n");
    check(eventQueue_isEmpty() && console_error_count() == 1, "NUL invalida la línea completa");

    reset_input();
    feed(std::string("START OUT 0\x1b[") + char(0) + "A\n");
    check(eventQueue_isEmpty() && console_error_count() == 1,
          "NUL dentro de ANSI también invalida la línea");

    reset_input();
    feed("START OUT ");
    serial_init();
    feed("0\n");
    check(eventQueue_isEmpty(), "reinicializar serial descarta la línea parcial");
}

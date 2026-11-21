// Pruebas de la consola: niveles acumulativos, prefijos, prompt y dominio CONSOLE.
#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <string>

#include "support/test_checks.h"
#include "config/machine_config.h"
#include "domains/domain_console.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"
#include "platform/transport/transport.h"

FakeSerial Serial;

int FakeSerial::available() const { return static_cast<int>(received.size() - read_index); }
int FakeSerial::read() { return available() ? static_cast<unsigned char>(received[read_index++]) : -1; }
void FakeSerial::write(char value) { sent += value; }
void FakeSerial::print(const char *text) { sent += text; }
void FakeSerial::println(const char *text)
{
    sent += text;
    sent += "\r\n";
}
void FakeSerial::inject(const std::string &text) { received += text; }
void FakeSerial::reset()
{
    received.clear();
    sent.clear();
    read_index = 0;
}

static unsigned checks = 0;
static unsigned failures = 0;

void check(bool condition, const char *description)
{
    ++checks;
    if (!condition)
    {
        ++failures;
        printf("FAIL: %s\n", description);
    }
}
void reset_console_capture() {}
unsigned console_error_count() { return 0; }

// Doble de la configuración persistente.
static MachineConfig fake_config = {};
static unsigned config_saves = 0;
const MachineConfig *machine_config_get() { return &fake_config; }
MachineConfig *machine_config_edit() { return &fake_config; }
void machine_config_mark_dirty() {}
bool machine_config_save()
{
    ++config_saves;
    return true;
}

// Doble de la consola por red: domain_console le pasa la contraseña.
static char telnet_pass[33] = "";
void telnet_set_password(const char *pass) { snprintf(telnet_pass, sizeof(telnet_pass), "%s", pass ? pass : ""); }
bool telnet_enabled() { return telnet_pass[0] != '\0'; }

static bool printed(const char *text)
{
    return Serial.output().find(text) != std::string::npos;
}

static void print_all_types()
{
    Console_Print(MSG_OUT, "out-msg");
    Console_Print(MSG_FORCE, "force-msg");
    Console_Print(MSG_ERR, "err-msg");
    Console_Print(MSG_LOG, "log-msg");
    Console_Print(MSG_DBG, "dbg-msg");
}

static void test_levels()
{
    struct LevelCase
    {
        ConsoleLevel level;
        bool err, log, dbg;
        const char *name;
    };
    const LevelCase cases[] = {
        {CONSOLE_SILENT, false, false, false, "SILENT"},
        {CONSOLE_QUIET, true, false, false, "QUIET"},
        {CONSOLE_LOG, true, true, false, "LOG"},
        {CONSOLE_DEBUG, true, true, true, "DEBUG"},
    };
    for (const LevelCase &c : cases)
    {
        Console_SetLevel(c.level);
        Console_RequestPrompt(); // sin prompt visible
        Serial.reset();
        print_all_types();
        check(printed("out-msg") && printed("force-msg"), c.name);
        check(printed("err-msg") == c.err, c.name);
        check(printed("log-msg") == c.log, c.name);
        check(printed("dbg-msg") == c.dbg, c.name);
        check(strcmp(Console_LevelName(c.level), c.name) == 0, "nombre del nivel");
    }

    Console_SetLevel(CONSOLE_QUIET);
    Console_SetLevel(static_cast<ConsoleLevel>(9));
    check(Console_GetLevel() == CONSOLE_QUIET, "nivel inválido ignorado");
    check(CONSOLE_DEFAULT_LEVEL == CONSOLE_LOG, "nivel por defecto: LOG");
}

static void test_message_counts()
{
    Console_SetLevel(CONSOLE_SILENT);
    const uint32_t errors = Console_MessageCount(MSG_ERR);
    const uint32_t logs = Console_MessageCount(MSG_LOG);
    const uint32_t outs = Console_MessageCount(MSG_OUT);
    Console_RequestPrompt();
    Serial.reset();
    Console_Print(MSG_ERR, "e");
    Console_Print(MSG_LOG, "l");
    Console_Print(MSG_OUT, "o");
    check(Console_MessageCount(MSG_ERR) == errors + 1 && Console_MessageCount(MSG_LOG) == logs + 1 &&
              Console_MessageCount(MSG_OUT) == outs + 1,
          "se cuentan todos los mensajes, también los filtrados");
    check(Serial.output() == "o\r\n", "el nivel solo filtra la salida");
    check(Console_MessageCount(static_cast<MessageType>(99)) == 0, "tipo inválido: 0");
}

static void test_prefixes_and_truncation()
{
    Console_SetLevel(CONSOLE_DEBUG);
    Console_RequestPrompt();
    Serial.reset();
    print_all_types();
    const std::string &out = Serial.output();
    check(out.find("out-msg\r\n") == 0, "MSG_OUT sin prefijo");
    check(printed("[FRC] force-msg") && printed("[ERR] err-msg") && printed("[LOG] log-msg") &&
              printed("[DBG] dbg-msg"),
          "prefijos por tipo");

    Serial.reset();
    std::string longText(200, 'x');
    Console_Print(MSG_OUT, "%s", longText.c_str());
    check(Serial.output() == std::string(127, 'x') + "\r\n", "mensajes de más de 127 caracteres se recortan");
}

static void test_prompt()
{
    Console_SetLevel(CONSOLE_LOG);
    Serial.reset();
    Console_RequestPrompt();
    Console_Update();
    check(Serial.output() == ">> ", "prompt mostrado");
    Console_Update();
    check(Serial.output() == ">> ", "el prompt no se repite sin motivo");

    // Mensaje que llega por su cuenta con el prompt a la vista
    Serial.reset();
    Console_Print(MSG_LOG, "MOTOR 0 homed");
    Console_Update();
    check(Serial.output() == "\r\n[LOG] MOTOR 0 homed\r\n>> ",
          "mensaje asíncrono en línea nueva y prompt repetido");

    // Comando: el prompt se pide antes de la respuesta: sin línea en blanco
    Serial.reset();
    Console_RequestPrompt();
    Console_Print(MSG_OUT, "CLOCK 2026-11-19 10:00:00 (RTC)");
    Console_Update();
    check(Serial.output() == "CLOCK 2026-11-19 10:00:00 (RTC)\r\n>> ",
          "respuesta a un comando sin línea en blanco y un único prompt");

    // Un mensaje filtrado no desplaza el prompt
    Serial.reset();
    Console_Print(MSG_DBG, "oculto");
    Console_Update();
    check(Serial.output().empty(), "mensaje filtrado: ni salida ni prompt nuevo");
}

static std::string mirrored;
static void mirror_capture(const char *text) { mirrored += text; }

static void test_transport_mirror()
{
    Console_SetLevel(CONSOLE_LOG);
    Console_RequestPrompt();
    Serial.reset();
    mirrored.clear();
    Transport_SetMirror(mirror_capture);
    Console_Print(MSG_OUT, "hola");
    Console_Update();
    check(mirrored == "hola\r\n>> " && Serial.output() == "hola\r\n>> ", "la copia recibe lo mismo que el puerto serie");
    Transport_SetMirror(nullptr);
    Console_Print(MSG_OUT, "solo serie");
    check(mirrored == "hola\r\n>> ", "sin copia, solo el puerto serie");
}

static Event console_event(EventType type, ParamType param, const char *text)
{
    Event evt = {};
    evt.domain = DOMAIN_CONSOLE;
    evt.type = type;
    evt.param = param;
    snprintf(evt.val_string, sizeof(evt.val_string), "%s", text);
    return evt;
}

static void test_console_pass()
{
    fake_config.console.net_pass[0] = '\0';
    Serial.reset();
    machine_console_handle(console_event(EVT_SET, PARAM_PASS, "corta"));
    machine_console_handle(console_event(EVT_SET, PARAM_PASS, "con espacio"));
    check(!telnet_enabled() && printed("[ERR] CONSOLE: PASS"), "contraseña corta o con espacios rechazada");

    Serial.reset();
    machine_console_handle(console_event(EVT_SET, PARAM_PASS, "secreto123"));
    check(telnet_enabled() && strcmp(fake_config.console.net_pass, "secreto123") == 0 &&
              printed("network console enabled"),
          "SET CONSOLE 0 PASS activa la consola por red");
    Serial.reset();
    machine_console_handle(console_event(EVT_GET, PARAM_UNKNOW, ""));
    check(printed("NET=enabled") && !printed("secreto123"), "GET indica si está activa sin mostrar la clave");

    machine_console_handle(console_event(EVT_SET, PARAM_PASS, ""));
    check(!telnet_enabled() && fake_config.console.net_pass[0] == '\0', "PASS \"\" la desactiva");

    snprintf(fake_config.console.net_pass, sizeof(fake_config.console.net_pass), "%s", "x y");
    fake_config.console.level = CONSOLE_LOG;
    Serial.reset();
    domain_console_init();
    check(!telnet_enabled() && fake_config.console.net_pass[0] == '\0' && printed("invalid stored PASS"),
          "contraseña guardada inválida: consola por red desactivada");
    snprintf(fake_config.console.net_pass, sizeof(fake_config.console.net_pass), "%s", "guardada99");
    domain_console_init();
    check(telnet_enabled(), "contraseña guardada: activa al arrancar");
}

static void test_console_domain()
{
    Console_SetLevel(CONSOLE_LOG);
    Console_RequestPrompt();
    const DomainOps *ops = domain_console_ops();
    check(ops && ops->handle && ops->get && !ops->safe_stop, "CONSOLE registra handle y get");

    Event evt = {};
    evt.domain = DOMAIN_CONSOLE;
    evt.type = EVT_SET;
    evt.param = PARAM_LEVEL;
    evt.value = 3;
    Serial.reset();
    machine_console_handle(evt);
    check(Console_GetLevel() == CONSOLE_DEBUG && printed("CONSOLE LEVEL=3 (DEBUG)"), "SET CONSOLE 0 LEVEL 3");

    evt.value = 4;
    Serial.reset();
    machine_console_handle(evt);
    check(Console_GetLevel() == CONSOLE_DEBUG && printed("[ERR] Usage"), "nivel fuera de rango rechazado");

    int32_t value = -1;
    check(ops->get(0, PARAM_LEVEL, &value) && value == 3, "GET CONSOLE 0 LEVEL");
    check(!ops->get(0, PARAM_STATE, &value) && !ops->get(1, PARAM_LEVEL, &value), "get no aplicable");

    config_saves = 0;
    evt.type = EVT_SAVE;
    evt.param = PARAM_UNKNOW;
    evt.value = 0;
    machine_console_handle(evt);
    check(fake_config.console.level == CONSOLE_DEBUG && config_saves == 1, "SAVE CONSOLE guarda el nivel");

    fake_config.console.level = CONSOLE_QUIET;
    domain_console_init();
    check(Console_GetLevel() == CONSOLE_QUIET, "nivel de arranque desde la configuración");
    fake_config.console.level = 7;
    domain_console_init();
    check(Console_GetLevel() == CONSOLE_QUIET, "nivel guardado inválido ignorado");
}

int main(int, char **)
{
    test_levels();
    test_message_counts();
    test_prefixes_and_truncation();
    test_prompt();
    test_console_domain();
    test_transport_mirror();
    test_console_pass();
    printf("%u comprobaciones, %u fallos (console)\n", checks, failures);
    return failures || checks == 0 ? 1 : 0;
}

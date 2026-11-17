#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>

#include <Arduino.h>
#include "support/test_checks.h"
#include "input/command/clasifer.h"
#include "input/command/evaluator.h"
#include "core/domains/domain_led.h"
#include "lib/utils/utils.h"
#include "modules/console/console.h"
#include "modules/led/led_module.h"

static unsigned checks = 0;
static unsigned failures = 0;
static unsigned gpio_writes = 0;
static char last_message[160];
static unsigned console_errors = 0;

void pinMode(uint8_t, uint8_t) {}
void digitalWrite(uint8_t, uint8_t) { ++gpio_writes; }
unsigned long millis() { return 0; }
void Console_Print(MessageType type, const char *format, ...)
{
    if (type == MSG_ERR)
        ++console_errors;
    va_list args;
    va_start(args, format);
    vsnprintf(last_message, sizeof(last_message), format, args);
    va_end(args);
}

void reset_console_capture()
{
    last_message[0] = '\0';
    console_errors = 0;
}

unsigned console_error_count() { return console_errors; }

void check(bool condition, const char *description)
{
    ++checks;
    if (!condition)
    {
        ++failures;
        printf("FAIL: %s\n", description);
    }
}

static void test_numbers()
{
    const char *invalid_numbers[] = {"", "+", "-", "12X", "1.2", " 12", "12 ",
                                     "2147483648", "-2147483649"};
    for (const char *text : invalid_numbers)
    {
        int32_t unchanged = 42;
        check(!utils_parse_int32(text, &unchanged), "conversión inválida rechazada");
        check(unchanged == 42, "conversión inválida no modifica el resultado");
    }
    int32_t unchanged = 42;
    check(!utils_parse_int32(nullptr, &unchanged), "texto nulo rechazado");
    check(!utils_parse_int32("12", nullptr), "destino nulo rechazado");

    struct NumberCase
    {
        const char *text;
        int32_t value;
    };
    const NumberCase valid[] = {
        {"0", 0}, {"+0", 0}, {"-0", 0}, {"00042", 42}, {"-1", -1},
        {"32767", 32767}, {"32768", 32768}, {"60000", 60000},
        {"2147483647", INT32_MAX}, {"-2147483648", INT32_MIN},
    };
    for (const NumberCase &item : valid)
    {
        char raw[1][32] = {};
        snprintf(raw[0], sizeof(raw[0]), "%s", item.text);
        Token token = {};
        check(classify_tokens(raw, 1, &token) == 0, item.text);
        check(token.type == TOKEN_NUMBER && token.number == item.value, item.text);
    }

    const char *invalid[] = {
        "2147483648", "-2147483649", "+2147483648",
        "9999999999999999999999999999999",
    };
    for (const char *text : invalid)
    {
        char raw[1][32] = {};
        snprintf(raw[0], sizeof(raw[0]), "%s", text);
        Token token = {};
        check(classify_tokens(raw, 1, &token) == 1, text);
        check(token.type == TOKEN_UNKNOWN, text);
    }

    // Se conserva la clasificación de texto existente en este bloque.
    char words[3][32] = {"OWEN", "12X", "-"};
    Token tokens[3] = {};
    check(classify_tokens(words, 3, tokens) == 0, "argumentos de texto");
    for (const Token &token : tokens)
        check(token.type == TOKEN_STRING, "texto no convertido a número");

    const char *times[] = {"32767", "32768", "60000"};
    const int32_t expected[] = {32767, 32768, 60000};
    for (unsigned i = 0; i < 3; ++i)
    {
        char raw[5][32] = {"SET", "LED", "1", "TIME", ""};
        snprintf(raw[4], sizeof(raw[4]), "%s", times[i]);
        Token typed[5] = {};
        Event event = {};
        check(classify_tokens(raw, 5, typed) == 0, "clasificar SET LED TIME");
        check(evaluate_command(typed, 5, &event), "construir SET LED TIME");
        check(event.id == 1 && event.param == PARAM_TIME && event.value == expected[i],
              "valor TIME conservado hasta el evento");
    }
}

static void test_ids()
{
    const int32_t ids[] = {-256, -1, 0, 1, 2, 255, 256, 257, INT32_MIN, INT32_MAX};
    for (int count : {3, 4, 5})
    {
        for (int32_t id : ids)
        {
            Token tokens[5] = {};
            tokens[0].type = TOKEN_CMD;
            tokens[0].cmd = count == 3 ? EVT_START : EVT_SET;
            tokens[1].type = TOKEN_DOMAIN;
            tokens[1].domain = DOMAIN_LED;
            tokens[2].type = TOKEN_NUMBER;
            tokens[2].number = id;
            tokens[3].type = count == 5 ? TOKEN_PARAM : TOKEN_NUMBER;
            if (count == 5)
                tokens[3].param = PARAM_TIME;
            else
                tokens[3].number = 1;
            tokens[4].type = TOKEN_NUMBER;
            tokens[4].number = 60000;

            Event event = {};
            const bool accepted = evaluate_command(tokens, count, &event);
            const bool representable = id >= 0 && id <= UINT8_MAX;
            char label[96];
            snprintf(label, sizeof(label), "%d tokens, ID=%ld", count, (long)id);
            check(accepted == representable, label);
            if (accepted && representable)
                check(event.id == id, "ID conservado antes de validar el dominio");
        }
    }

    // El evaluador comprueba representabilidad; el módulo comprueba instancias.
    check(led::LedHelper::isValid(0), "LED 0 existente");
    check(led::LedHelper::isValid(1), "LED 1 existente");
    check(!led::LedHelper::isValid(2), "LED 2 inexistente");
    check(!led::LedHelper::isValid(255), "LED 255 inexistente");
}

static void test_led_limits()
{
    led::led_init();
    for (uint8_t id : {uint8_t(0), uint8_t(1)})
    {
        check(led::setState(id, 1), "estado válido en cada LED");
        check(led::setTime(id, 60000), "tiempo 60000 aceptado por el módulo");
        check(led::getTime(id) == 60000, "tiempo 60000 conservado en el driver");
        Event query = {};
        query.type = EVT_GET;
        query.domain = DOMAIN_LED;
        query.id = id;
        query.param = PARAM_TIME;
        machine_led_handle(query);
        check(strstr(last_message, "time-> 60000") != nullptr, "GET muestra el tiempo completo");
        check(led::setDuty(id, 50), "duty válido en cada LED");
        check(led::getDuty(id) == 50, "duty conservado");

        const unsigned before = gpio_writes;
        check(!led::setDuty(id, -1), "duty negativo rechazado");
        check(!led::setDuty(id, 101), "duty mayor de 100 rechazado");
        check(!led::setDuty(id, 256), "duty 256 no se convierte en 0");
        check(!led::setTime(id, -1), "tiempo negativo rechazado");
        check(!led::setTime(id, 60001), "tiempo mayor de 60000 rechazado");
        check(!led::setState(id, -256), "estado negativo no se convierte en OFF");
        check(!led::setState(id, 256), "estado 256 no se convierte en OFF");
        check(led::getTime(id) == 60000 && led::getDuty(id) == 50,
              "valor inválido no modifica la configuración activa");
        check(gpio_writes == before, "valor inválido no modifica GPIO");
    }

    const unsigned before = gpio_writes;
    for (uint8_t id : {uint8_t(2), uint8_t(255)})
    {
        check(!led::setDuty(id, 50), "ID inválido en setDuty");
        check(!led::setTime(id, 1000), "ID inválido en setTime");
        check(!led::setState(id, 1), "ID inválido en setState");
        check(!led::saveTime(id, 1000), "ID inválido en saveTime");
        check(!led::start(id), "ID inválido en start");
        check(!led::stop(id), "ID inválido en stop");
        check(led::getTime(id) == -1, "ID inválido en getTime");
        check(led::getDuty(id) == -1, "ID inválido en getDuty");
    }
    check(gpio_writes == before, "ID inválido no modifica GPIO");
}

int main(int argc, char **argv)
{
    const char *group = argc > 1 ? argv[1] : "all";
    if (strcmp(group, "all") == 0 || strcmp(group, "numbers") == 0)
        test_numbers();
    if (strcmp(group, "all") == 0 || strcmp(group, "ids") == 0)
        test_ids();
    if (strcmp(group, "all") == 0 || strcmp(group, "led") == 0)
        test_led_limits();
    if (strcmp(group, "all") == 0 || strcmp(group, "input") == 0)
    {
        test_parser_input();
        test_serial_input();
    }
    printf("%u comprobaciones, %u fallos (%s)\n", checks, failures, group);
    return failures || checks == 0 ? 1 : 0;
}

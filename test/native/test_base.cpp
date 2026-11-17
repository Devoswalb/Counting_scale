#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>

#include <Arduino.h>
#include "support/test_checks.h"
#include "input/command/clasifer.h"
#include "input/command/evaluator.h"
#include "domains/domain_led.h"
#include "lib/utils/utils.h"
#include "modules/console/console.h"
#include "modules/led/led_module.h"
#include "modules/persistence/persistence.h"
#include "core/event/event_queue.h"
#include "core/fsm/machine.h"
#include "lib/datetime/datetime.h"
#include "config/actuators.h"
#include "domains/domain_output.h"
#include "modules/output/output.h"

static unsigned checks = 0;
static unsigned failures = 0;
static unsigned gpio_writes = 0;
static char last_message[160];
static unsigned console_errors = 0;

// Dobles de hardware: nivel de cada pin, duty PWM por pin y reloj manual.
static uint8_t pin_level[64];
static uint32_t pwm_duty[64];
static unsigned long fake_now = 0;
void pinMode(uint8_t, uint8_t) {}
void digitalWrite(uint8_t pin, uint8_t value)
{
    ++gpio_writes;
    pin_level[pin & 63] = value;
}
bool ledcAttach(uint8_t, uint32_t, uint8_t) { return true; }
bool ledcWrite(uint8_t pin, uint32_t duty)
{
    pwm_duty[pin & 63] = duty;
    return true;
}
unsigned long millis() { return fake_now; }
void Console_Print(MessageType type, const char *format, ...)
{
    if (type == MSG_ERR)
        ++console_errors;
    va_list args;
    va_start(args, format);
    vsnprintf(last_message, sizeof(last_message), format, args);
    va_end(args);
}

// Doble de la configuración persistente: en RAM, cuenta los guardados.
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
        check(led::getConfigTime(id) == -1, "ID inválido en getConfigTime");
        check(!led::start(id), "ID inválido en start");
        check(!led::stop(id), "ID inválido en stop");
        check(led::getTime(id) == -1, "ID inválido en getTime");
        check(led::getDuty(id) == -1, "ID inválido en getDuty");
    }
    check(gpio_writes == before, "ID inválido no modifica GPIO");
}

static void test_single_word_commands()
{
    for (EventType cmd : {EVT_START, EVT_STOP, EVT_RESET, EVT_GET})
    {
        Token token = {};
        token.type = TOKEN_CMD;
        token.cmd = cmd;
        Event event = {};
        check(evaluate_command(&token, 1, &event), "comando de una palabra aceptado");
        check(event.type == cmd && event.domain == DOMAIN_SYSTEM && event.id == 0,
              "comando de una palabra va al dominio SYSTEM");
    }

    char raw[1][32] = {"reset"};
    Token token = {};
    check(classify_tokens(raw, 1, &token) == 0 && token.type == TOKEN_CMD &&
              token.cmd == EVT_RESET,
          "RESET reconocido sin distinguir mayúsculas");
}

// Un LED en marcha aplica al momento los cambios de TIME y DUTY, también
// desde encendido fijo (duty 100) y hacia apagado (duty 0).
static void test_led_running_reapply()
{
    led::led_init();
    led::stop(0);
    check(led::setTime(0, 1000) && led::setDuty(0, 100), "LED configurado 1000 ms / 100 %");
    check(led::getDuty(0) == 0, "configurar con el LED parado no lo enciende");
    check(led::start(0) && led::getDuty(0) == 100 && led::getTime(0) == 0, "START con duty 100 = fijo");
    check(led::setDuty(0, 50) && led::getDuty(0) == 50 && led::getTime(0) == 1000,
          "en marcha, DUTY 50 pasa de fijo a parpadeo");
    check(led::setTime(0, 400) && led::getTime(0) == 400 && led::getDuty(0) == 50,
          "en marcha, TIME se aplica al momento");
    check(led::setDuty(0, 0) && led::getDuty(0) == 0, "en marcha, DUTY 0 apaga");
    check(led::setDuty(0, 30) && led::getDuty(0) == 0,
          "tras apagarse por DUTY 0, un DUTY nuevo no lo enciende sin START");
    check(led::start(0) && led::getDuty(0) == 30 && led::getTime(0) == 400, "START reanuda con lo configurado");
    led::stop(0);
}

static void test_led_domain_config()
{
    led::led_init();
    const DomainOps *ops = domain_led_ops();
    check(ops && ops->handle && ops->get && ops->safe_stop, "LED registra handle, get y safe_stop");

    // Arranque: la configuración persistente se aplica a cada LED.
    fake_config.led[0].time_ms = 1500;
    fake_config.led[0].duty = 30;
    fake_config.led[1].time_ms = 800;
    fake_config.led[1].duty = 70;
    domain_led_init();
    int32_t value = 0;
    check(ops->get(0, PARAM_TIME, &value) && value == 1500, "tiempo inicial desde la configuración");
    check(ops->get(1, PARAM_DUTY, &value) && value == 70, "duty inicial desde la configuración");
    check(!ops->get(0, PARAM_SPEED, &value), "parámetro no soportado por get");
    check(!ops->get(2, PARAM_TIME, &value), "ID inexistente en get");

    // SAVE LED <id> TIME <ms>: cambia el tiempo y lo guarda.
    config_saves = 0;
    Event save = {};
    save.type = EVT_SAVE;
    save.domain = DOMAIN_LED;
    save.id = 1;
    save.param = PARAM_TIME;
    save.value = 2500;
    machine_led_handle(save);
    check(fake_config.led[1].time_ms == 2500 && fake_config.led[1].duty == 70,
          "SAVE LED TIME guarda tiempo y conserva duty");
    check(config_saves == 1, "SAVE LED TIME escribe la configuración una vez");

    // SAVE LED <id>: guarda los valores configurados aunque el LED esté apagado.
    led::setDuty(0, 45);
    save.id = 0;
    save.param = PARAM_UNKNOW;
    save.value = 0;
    machine_led_handle(save);
    check(fake_config.led[0].duty == 45 && fake_config.led[0].time_ms == 1500,
          "SAVE LED guarda los valores configurados");

    save.value = 70000;
    save.param = PARAM_TIME;
    const unsigned before = config_saves;
    machine_led_handle(save);
    check(config_saves == before, "SAVE con tiempo fuera de rango no guarda");

    // Paro seguro: todos los LEDs apagados.
    led::start(0);
    led::start(1);
    ops->safe_stop();
    check(led::getDuty(0) == 0 && led::getDuty(1) == 0, "safe_stop apaga todos los LEDs");
}

// Dominio de prueba para la FSM: cuenta eventos recibidos y paros seguros.
static unsigned fsm_handled = 0;
static unsigned fsm_safe_stops = 0;
static void fake_handle(const Event &) { ++fsm_handled; }
static void fake_safe_stop() { ++fsm_safe_stops; }
static bool fake_get(uint8_t id, ParamType param, int32_t *out)
{
    if (id != 3 || param != PARAM_SPEED)
        return false;
    *out = 42;
    return true;
}
static const DomainOps FAKE_OPS = {fake_handle, fake_get, fake_safe_stop};

static unsigned state_changes = 0;
static void count_state_change(MachineState, MachineState) { ++state_changes; }

static void push_and_run(EventType type, DomainType domain)
{
    Event evt = {};
    evt.type = type;
    evt.domain = domain;
    eventQueue_push(evt);
    machine_update();
}

static void test_fsm()
{
    eventQueue_init();
    machine_init();
    machine_register_domain(DOMAIN_MOTOR, &FAKE_OPS);
    machine_add_state_listener(count_state_change);
    fsm_handled = fsm_safe_stops = state_changes = 0;

    check(machine_get_state() == MS_IDLE, "arranca en IDLE");

    int32_t value = 0;
    check(machine_get_param(DOMAIN_MOTOR, 3, PARAM_SPEED, &value) && value == 42,
          "machine_get_param delega en el dominio");
    check(!machine_get_param(DOMAIN_SENSOR, 0, PARAM_STATE, &value), "dominio sin registrar en get");

    push_and_run(EVT_SET, DOMAIN_MOTOR);
    check(fsm_handled == 1, "IDLE entrega SET al dominio");

    push_and_run(EVT_START, DOMAIN_SYSTEM);
    check(machine_get_state() == MS_RUNNING && state_changes == 1, "START global pasa a RUNNING");
    push_and_run(EVT_STOP, DOMAIN_SYSTEM);
    check(machine_get_state() == MS_IDLE && fsm_safe_stops == 1, "STOP global vuelve a IDLE con paro seguro");

    // Parada de emergencia
    machine_set_estop(true);
    check(machine_get_state() == MS_ESTOP && fsm_safe_stops == 2, "E-STOP para todas las salidas");
    push_and_run(EVT_SET, DOMAIN_MOTOR);
    push_and_run(EVT_START, DOMAIN_MOTOR);
    check(fsm_handled == 1, "E-STOP bloquea SET y START");
    push_and_run(EVT_GET, DOMAIN_MOTOR);
    check(fsm_handled == 2, "E-STOP permite GET");
    push_and_run(EVT_RESET, DOMAIN_SYSTEM);
    check(machine_get_state() == MS_ESTOP, "RESET rechazado con la seta pulsada");
    machine_set_estop(false);
    check(machine_get_state() == MS_ESTOP, "liberar la seta no rearma sola");
    push_and_run(EVT_START, DOMAIN_SYSTEM);
    check(machine_get_state() == MS_ESTOP, "START no sale de E-STOP");
    push_and_run(EVT_RESET, DOMAIN_SYSTEM);
    check(machine_get_state() == MS_IDLE, "liberar + RESET vuelve a IDLE");

    // Fallo
    machine_raise_fault(FAULT_HW);
    check(machine_get_state() == MS_FAULT && machine_get_fault() == FAULT_HW, "fallo pasa a FAULT");
    push_and_run(EVT_SET, DOMAIN_MOTOR);
    check(fsm_handled == 2, "FAULT bloquea SET");
    push_and_run(EVT_RESET, DOMAIN_SYSTEM);
    check(machine_get_state() == MS_IDLE && machine_get_fault() == FAULT_NONE, "RESET borra el fallo");

    // E-STOP tiene prioridad sobre un fallo posterior
    machine_set_estop(true);
    machine_raise_fault(FAULT_HW);
    check(machine_get_state() == MS_ESTOP, "un fallo no sustituye a E-STOP");
    machine_set_estop(false);
    push_and_run(EVT_RESET, DOMAIN_SYSTEM);
    check(machine_get_state() == MS_IDLE, "rearme tras E-STOP con fallo pendiente");

    // Eventos de interfaz siempre llegan
    machine_register_domain(DOMAIN_MENU, &FAKE_OPS);
    machine_set_estop(true);
    Event key = {};
    key.type = EVT_KEY_PRESS;
    key.domain = DOMAIN_MENU;
    eventQueue_push(key);
    machine_update();
    check(fsm_handled == 3, "teclas de la interfaz permitidas en E-STOP");
    machine_set_estop(false);
    push_and_run(EVT_RESET, DOMAIN_SYSTEM);

    // Cola llena: se cuentan los descartes
    eventQueue_init();
    for (unsigned i = 0; i < EVENT_QUEUE_SIZE + 3; i++)
    {
        Event evt = {};
        eventQueue_push(evt);
    }
    check(eventQueue_dropped() == 3, "eventos descartados por cola llena contados");
    eventQueue_init();
}

static bool same_datetime(const DateTime &a, const DateTime &b)
{
    return a.year == b.year && a.month == b.month && a.day == b.day &&
           a.hour == b.hour && a.minute == b.minute && a.second == b.second;
}

static void test_datetime()
{
    struct EpochCase
    {
        DateTime dt;
        uint32_t epoch;
        uint8_t weekday;
    };
    // Valores de referencia calculados con Python (calendar.timegm, isoweekday).
    const EpochCase cases[] = {
        {{2000, 1, 1, 0, 0, 0}, 946684800UL, 6},
        {{2026, 11, 16, 22, 45, 10}, 1794869110UL, 1},
        {{2099, 12, 31, 23, 59, 59}, 4102444799UL, 4},
        {{2024, 2, 29, 12, 0, 0}, 1709208000UL, 4},
    };
    for (const EpochCase &c : cases)
    {
        check(datetime_to_epoch(&c.dt) == c.epoch, "fecha a epoch");
        DateTime back = {};
        datetime_from_epoch(c.epoch, &back);
        check(same_datetime(back, c.dt), "epoch a fecha");
        check(datetime_weekday(&c.dt) == c.weekday, "día de la semana ISO");
    }

    // Recorrido completo 2000..2099: días consecutivos y conversión reversible.
    DateTime day = {2000, 1, 1, 0, 0, 0};
    uint32_t expected_epoch = 946684800UL;
    bool all_ok = true;
    while (day.year <= DATETIME_MAX_YEAR)
    {
        DateTime back = {};
        datetime_from_epoch(datetime_to_epoch(&day), &back);
        if (datetime_to_epoch(&day) != expected_epoch || !same_datetime(back, day))
            all_ok = false;
        expected_epoch += 86400UL;
        if (++day.day > datetime_days_in_month(day.year, day.month))
        {
            day.day = 1;
            if (++day.month > 12)
            {
                day.month = 1;
                ++day.year;
            }
        }
    }
    check(all_ok, "36525 días consecutivos 2000..2099");

    check(datetime_is_leap_year(2000) && datetime_is_leap_year(2024), "años bisiestos");
    check(!datetime_is_leap_year(2023) && !datetime_is_leap_year(2100), "años no bisiestos");

    // Validación
    DateTime bad = {2023, 2, 29, 0, 0, 0};
    check(!datetime_is_valid(&bad), "29 de febrero en año no bisiesto");
    bad = {1999, 12, 31, 0, 0, 0};
    check(!datetime_is_valid(&bad), "año anterior a 2000");
    bad = {2026, 4, 31, 0, 0, 0};
    check(!datetime_is_valid(&bad), "31 de abril");
    bad = {2026, 1, 1, 24, 0, 0};
    check(!datetime_is_valid(&bad), "hora 24");

    // Texto
    DateTime dt = {2026, 1, 1, 8, 30, 15};
    check(datetime_parse_date("2024-02-29", &dt) && dt.year == 2024 && dt.month == 2 &&
              dt.day == 29 && dt.hour == 8 && dt.minute == 30,
          "fecha válida conserva la hora");
    check(datetime_parse_time("22:45:10", &dt) && dt.hour == 22 && dt.minute == 45 &&
              dt.second == 10 && dt.day == 29,
          "hora válida conserva la fecha");
    check(datetime_parse_time("07:05", &dt) && dt.hour == 7 && dt.minute == 5 && dt.second == 0,
          "HH:MM pone segundos a 0");
    const DateTime before = dt;
    const char *bad_dates[] = {"2023-02-29", "2026-13-01", "2026-1-01", "2026-11-16x",
                               "1999-12-31", "2026/11/16", ""};
    for (const char *text : bad_dates)
        check(!datetime_parse_date(text, &dt) && same_datetime(dt, before), text);
    const char *bad_times[] = {"24:00", "23:60", "23:59:60", "12:5", "12:30:", "7:30", "12:30:00x"};
    for (const char *text : bad_times)
        check(!datetime_parse_time(text, &dt) && same_datetime(dt, before), text);

    char text[DATETIME_TEXT_LEN];
    const DateTime fmt = {2026, 3, 7, 9, 5, 2};
    datetime_format(&fmt, text, sizeof(text));
    check(strcmp(text, "2026-03-07 09:05:02") == 0, "formato YYYY-MM-DD HH:MM:SS");

    // Registros RTC
    const DateTime ref = {2026, 11, 16, 22, 45, 10};
    uint8_t regs[DATETIME_RTC_REG_COUNT];
    datetime_to_rtc_regs(&ref, regs);
    const uint8_t expected_regs[DATETIME_RTC_REG_COUNT] = {0x10, 0x45, 0x22, 1, 0x16, 0x11, 0x26};
    check(memcmp(regs, expected_regs, sizeof(regs)) == 0, "codificación BCD de registros");
    DateTime decoded = {};
    bool halted = true;
    check(datetime_from_rtc_regs(regs, &decoded, &halted) && same_datetime(decoded, ref) && !halted,
          "decodificación de registros");

    uint8_t pm[DATETIME_RTC_REG_COUNT] = {0x00, 0x00, 0x40 | 0x20 | 0x10, 1, 0x01, 0x01, 0x26};
    check(datetime_from_rtc_regs(pm, &decoded, nullptr) && decoded.hour == 22, "modo 12 h: 10 PM");
    pm[2] = 0x40 | 0x12;
    check(datetime_from_rtc_regs(pm, &decoded, nullptr) && decoded.hour == 0, "modo 12 h: 12 AM");
    pm[2] = 0x40 | 0x20 | 0x12;
    check(datetime_from_rtc_regs(pm, &decoded, nullptr) && decoded.hour == 12, "modo 12 h: 12 PM");

    uint8_t century[DATETIME_RTC_REG_COUNT] = {0x00, 0x00, 0x00, 1, 0x16, 0x80 | 0x11, 0x26};
    check(datetime_from_rtc_regs(century, &decoded, nullptr) && decoded.month == 11,
          "bit de siglo del DS3231 ignorado");

    uint8_t stopped[DATETIME_RTC_REG_COUNT] = {0x80, 0x00, 0x00, 1, 0x01, 0x01, 0x26};
    check(datetime_from_rtc_regs(stopped, &decoded, &halted) && halted, "bit CH detectado");

    uint8_t garbage[DATETIME_RTC_REG_COUNT] = {0x1A, 0x00, 0x00, 1, 0x01, 0x01, 0x26};
    check(!datetime_from_rtc_regs(garbage, &decoded, nullptr), "BCD inválido rechazado");
    uint8_t feb30[DATETIME_RTC_REG_COUNT] = {0x00, 0x00, 0x00, 1, 0x30, 0x02, 0x26};
    check(!datetime_from_rtc_regs(feb30, &decoded, nullptr), "30 de febrero rechazado");
    uint8_t blank[DATETIME_RTC_REG_COUNT] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    check(!datetime_from_rtc_regs(blank, &decoded, nullptr), "registros sin inicializar rechazados");

    // Fecha y hora a la vez
    DateTime both = {2026, 1, 1, 0, 0, 0};
    check(datetime_parse_datetime("2026-11-16 22:45", &both) && both.year == 2026 &&
              both.month == 11 && both.day == 16 && both.hour == 22 && both.minute == 45 &&
              both.second == 0,
          "YYYY-MM-DD HH:MM");
    check(datetime_parse_datetime("2024-02-29 23:59:59", &both) && both.day == 29 && both.second == 59,
          "YYYY-MM-DD HH:MM:SS");
    const DateTime both_before = both;
    const char *bad_both[] = {"2026-11-16", "2026-11-16  22:45", "2026-11-1622:45",
                              "2023-02-29 10:00", "2026-11-16 24:00", "2026-11", ""};
    for (const char *text : bad_both)
        check(!datetime_parse_datetime(text, &both) && same_datetime(both, both_before), text);

    // Ajuste por campo (menú y SET CLOCK 0 <campo> <valor>)
    DateTime f = {2024, 1, 31, 10, 20, 30};
    check(datetime_set_field(&f, DT_FIELD_MONTH, 2) && f.month == 2 && f.day == 29,
          "31 de enero -> febrero bisiesto recorta a 29");
    check(datetime_set_field(&f, DT_FIELD_YEAR, 2025) && f.year == 2025 && f.day == 28,
          "29 de febrero -> año no bisiesto recorta a 28");
    check(!datetime_set_field(&f, DT_FIELD_DAY, 29) && f.day == 28, "día inexistente rechazado");
    check(datetime_set_field(&f, DT_FIELD_DAY, 1) && f.day == 1, "día válido");
    check(datetime_set_field(&f, DT_FIELD_HOUR, 23) && f.hour == 23, "hora válida");
    check(datetime_set_field(&f, DT_FIELD_MINUTE, 0) && f.minute == 0, "minuto válido");
    check(datetime_set_field(&f, DT_FIELD_SECOND, 59) && f.second == 59, "segundo válido");
    const DateTime f_before = f;
    struct FieldCase
    {
        DateTimeField field;
        int32_t value;
    };
    const FieldCase bad_fields[] = {
        {DT_FIELD_YEAR, 1999}, {DT_FIELD_YEAR, 2100}, {DT_FIELD_MONTH, 0}, {DT_FIELD_MONTH, 13},
        {DT_FIELD_DAY, 0}, {DT_FIELD_HOUR, -1}, {DT_FIELD_HOUR, 24}, {DT_FIELD_MINUTE, 60},
        {DT_FIELD_SECOND, -1}, {DT_FIELD_SECOND, 60}, {DT_FIELD_COUNT, 1},
    };
    for (const FieldCase &c : bad_fields)
        check(!datetime_set_field(&f, c.field, c.value) && same_datetime(f, f_before),
              "campo fuera de rango no modifica la fecha");
    check(datetime_get_field(&f, DT_FIELD_YEAR) == 2025 && datetime_get_field(&f, DT_FIELD_SECOND) == 59,
          "lectura de campos");

    // Lenguaje de comandos: SET CLOCK 0 HOUR 14
    char raw[5][32] = {"set", "clock", "0", "hour", "14"};
    Token typed[5] = {};
    Event event = {};
    check(classify_tokens(raw, 5, typed) == 0, "clasificar SET CLOCK 0 HOUR 14");
    check(evaluate_command(typed, 5, &event) && event.type == EVT_SET &&
              event.domain == DOMAIN_CLOCK && event.param == PARAM_HOUR && event.value == 14,
          "evento SET CLOCK HOUR");
    const char *fields[] = {"YEAR", "MONTH", "DAY", "HOUR", "MINUTE", "SECOND"};
    const ParamType params[] = {PARAM_YEAR, PARAM_MONTH, PARAM_DAY, PARAM_HOUR, PARAM_MINUTE, PARAM_SECOND};
    for (unsigned i = 0; i < 6; i++)
    {
        char word[1][32] = {};
        snprintf(word[0], sizeof(word[0]), "%s", fields[i]);
        Token token = {};
        check(classify_tokens(word, 1, &token) == 0 && token.type == TOKEN_PARAM &&
                  token.param == params[i],
              fields[i]);
    }
}

static void advance(unsigned long ms)
{
    fake_now += ms;
    output_update();
}

static void test_outputs()
{
    const uint8_t RELAY = 0, PWM = 1;
    const uint8_t relay_pin = ACTUATOR_TABLE[RELAY].pin;
    const uint8_t pwm_pin = ACTUATOR_TABLE[PWM].pin;
    check(ACTUATOR_COUNT == 2 && !output_is_pwm(RELAY) && output_is_pwm(PWM),
          "tabla: RELAY1 digital y PWM1 PWM");

    fake_now = 1000;
    pin_level[relay_pin] = LOW;
    pwm_duty[pwm_pin] = 999;
    output_init();
    check(pin_level[relay_pin] == HIGH, "relé activo en bajo arranca inactivo (pin HIGH)");
    check(pwm_duty[pwm_pin] == 0, "PWM arranca a 0");
    check(output_get_state(RELAY) == 0 && output_get_state(PWM) == 0, "todo apagado al iniciar");

    // Encendido / apagado con polaridad invertida
    check(output_set_state(RELAY, 1) && pin_level[relay_pin] == LOW && output_get_state(RELAY) == 1,
          "ON activo en bajo pone el pin a LOW");
    check(output_set_state(RELAY, 0) && pin_level[relay_pin] == HIGH, "OFF vuelve a HIGH");

    // Pulso
    check(output_pulse(RELAY, 500) && output_get_state(RELAY) == 1, "pulso activa la salida");
    advance(499);
    check(output_get_state(RELAY) == 1, "pulso sigue activo a 499 ms");
    advance(1);
    check(output_get_state(RELAY) == 0 && pin_level[relay_pin] == HIGH, "pulso termina a 500 ms");

    // Parpadeo: 1000 ms, 25 %
    check(output_set_time(RELAY, 1000) && output_set_duty(RELAY, 25), "parámetros de parpadeo");
    check(output_get_state(RELAY) == 0, "configurar no enciende");
    check(output_start(RELAY) && output_get_state(RELAY) == 1, "START empieza en fase encendida");
    advance(249);
    check(output_get_state(RELAY) == 1, "encendido durante 250 ms");
    advance(1);
    check(output_get_state(RELAY) == 0, "apagado tras 250 ms");
    advance(749);
    check(output_get_state(RELAY) == 0, "apagado durante 750 ms");
    advance(1);
    check(output_get_state(RELAY) == 1, "nuevo ciclo a 1000 ms");
    check(output_stop(RELAY) && output_get_state(RELAY) == 0, "STOP apaga el parpadeo");
    advance(2000);
    check(output_get_state(RELAY) == 0, "tras STOP no vuelve a encenderse");

    // PWM
    check(!output_pulse(PWM, 100), "PWM no admite pulso");
    check(!output_set_time(PWM, 100), "PWM no admite TIME");
    check(output_set_duty(PWM, 40) && pwm_duty[pwm_pin] == 0, "nivel configurado sin encender");
    check(output_set_state(PWM, 1) && pwm_duty[pwm_pin] == (1023UL * 40) / 100, "STATE 1 aplica el nivel");
    check(output_set_duty(PWM, 80) && pwm_duty[pwm_pin] == (1023UL * 80) / 100, "nivel aplicado en marcha");
    check(output_get_duty(PWM) == 80 && output_get_state(PWM) == 1, "lecturas PWM");
    check(output_stop(PWM) && pwm_duty[pwm_pin] == 0 && output_get_duty(PWM) == 80,
          "STOP pone 0 y conserva el nivel configurado");
    check(output_start(PWM) && pwm_duty[pwm_pin] == (1023UL * 80) / 100, "START reaplica el nivel");

    // Valores e ids inválidos: sin efecto
    const unsigned writes = gpio_writes;
    const uint32_t duty_before = pwm_duty[pwm_pin];
    check(!output_set_state(RELAY, 2) && !output_set_state(RELAY, -1), "STATE fuera de 0..1");
    check(!output_pulse(RELAY, 0) && !output_pulse(RELAY, 60001), "PULSE fuera de 1..60000");
    check(!output_set_time(RELAY, -1) && !output_set_time(RELAY, 60001), "TIME fuera de rango");
    check(!output_set_duty(PWM, 101) && !output_set_duty(PWM, -1), "DUTY fuera de rango");
    check(!output_set_state(2, 1) && !output_start(2) && !output_stop(2) && output_get_state(2) == -1,
          "id inexistente");
    check(gpio_writes == writes && pwm_duty[pwm_pin] == duty_before, "inválidos no tocan el hardware");

    // Estado seguro
    output_set_state(RELAY, 1);
    output_all_off();
    check(output_get_state(RELAY) == 0 && output_get_state(PWM) == 0 && pwm_duty[pwm_pin] == 0 &&
              pin_level[relay_pin] == HIGH,
          "all_off apaga todos los actuadores");
}

static void test_output_domain()
{
    fake_now = 5000;
    output_init();
    const DomainOps *ops = domain_output_ops();
    check(ops && ops->handle && ops->get && ops->safe_stop, "OUT registra handle, get y safe_stop");

    fake_config.out[0].time_ms = 600;
    fake_config.out[0].duty = 10;
    fake_config.out[1].time_ms = 0;
    fake_config.out[1].duty = 65;
    domain_output_init();
    int32_t value = 0;
    check(ops->get(0, PARAM_TIME, &value) && value == 600, "TIME de arranque desde la configuración");
    check(ops->get(1, PARAM_DUTY, &value) && value == 65, "nivel PWM de arranque desde la configuración");
    check(ops->get(0, PARAM_STATE, &value) && value == 0, "arranque apagado");
    check(!ops->get(0, PARAM_SPEED, &value) && !ops->get(5, PARAM_STATE, &value), "get no aplicable");

    Event evt = {};
    evt.domain = DOMAIN_OUTPUT;
    evt.type = EVT_SET;
    evt.id = 0;
    evt.param = PARAM_STATE;
    evt.value = 1;
    machine_output_handle(evt);
    check(output_get_state(0) == 1, "SET OUT 0 STATE 1");

    reset_console_capture();
    evt.id = 1;
    evt.param = PARAM_PULSE;
    evt.value = 100;
    machine_output_handle(evt);
    check(console_error_count() == 1 && strstr(last_message, "PWM") != nullptr,
          "PULSE en salida PWM informa del error");

    evt.id = 0;
    evt.param = PARAM_TIME;
    evt.value = 2000;
    machine_output_handle(evt);
    config_saves = 0;
    evt.type = EVT_SAVE;
    evt.param = PARAM_UNKNOW;
    evt.value = 0;
    machine_output_handle(evt);
    check(fake_config.out[0].time_ms == 2000 && fake_config.out[0].duty == 10 && config_saves == 1,
          "SAVE OUT guarda TIME y DUTY");

    output_set_state(1, 1);
    ops->safe_stop();
    check(output_get_state(0) == 0 && output_get_state(1) == 0, "safe_stop apaga todos los actuadores");
}

int main(int argc, char **argv)
{
    const char *group = argc > 1 ? argv[1] : "all";
    if (strcmp(group, "all") == 0 || strcmp(group, "numbers") == 0)
        test_numbers();
    if (strcmp(group, "all") == 0 || strcmp(group, "ids") == 0)
        test_ids();
    if (strcmp(group, "all") == 0 || strcmp(group, "led") == 0)
    {
        test_led_limits();
        test_led_running_reapply();
        test_led_domain_config();
    }
    if (strcmp(group, "all") == 0 || strcmp(group, "ids") == 0)
        test_single_word_commands();
    if (strcmp(group, "all") == 0 || strcmp(group, "fsm") == 0)
        test_fsm();
    if (strcmp(group, "all") == 0 || strcmp(group, "clock") == 0)
        test_datetime();
    if (strcmp(group, "all") == 0 || strcmp(group, "output") == 0)
    {
        test_outputs();
        test_output_domain();
    }
    if (strcmp(group, "all") == 0 || strcmp(group, "input") == 0)
    {
        test_parser_input();
        test_serial_input();
    }
    printf("%u comprobaciones, %u fallos (%s)\n", checks, failures, group);
    return failures || checks == 0 ? 1 : 0;
}

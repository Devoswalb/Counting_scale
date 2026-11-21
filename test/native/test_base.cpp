#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>
#include <string>

#include <Arduino.h>
#include "support/test_checks.h"
#include "input/command/clasifer.h"
#include "input/command/evaluator.h"
#include "lib/utils/utils.h"
#include "modules/console/console.h"
#include "modules/led/status_led.h"
#include "drivers/led_pwm/led_pwm.h"
#include "config/pins.h"
#include "modules/persistence/persistence.h"
#include "core/event/event_queue.h"
#include "core/fsm/machine.h"
#include "lib/datetime/datetime.h"
#include "config/actuators.h"
#include "domains/domain_output.h"
#include "modules/output/output.h"
#include "config/sensors.h"
#include "domains/domain_sensor.h"
#include "modules/sensor/sensor.h"
#include "config/motors.h"
#include "domains/domain_motor.h"
#include "modules/motor/motor.h"
#include "support/fake_stepper.h"
#include "core/help/command_help.h"
#include "domains/domain_custom.h"
#include "domains/domain_recipe.h"
#include "input/recipe/recipe_runner.h"
#include "domains/domain_wifi.h"
#include "modules/net/net.h"
#include "modules/net/status_report.h"
#include "support/fake_wifi.h"
#include "modules/net/console_session.h"
#include "modules/net/telnet_console.h"
#include "platform/transport/transport.h"
#include "domains/domain_counter.h"
#include "modules/counter/counter.h"
#include "domains/domain_factory.h"
#include "domains/domain_splash.h"
#include "modules/ui/splash.h"
#include "modules/ui/menu_format.h"
#include "modules/ui/dashboard.h"
#include "modules/system/system.h"
#include "modules/display/display_select.h"
#include "core/model/bitmask.h"
#include "core/model/domain_capabilities.h"
#include "core/model/names.h"

static unsigned checks = 0;
static unsigned failures = 0;
static unsigned gpio_writes = 0;
static char last_message[160];
static std::string console_log; // todo lo impreso desde reset_console_capture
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
static uint8_t input_level[64];
static uint32_t input_mv[64];
int digitalRead(uint8_t pin) { return input_level[pin & 63]; }
uint32_t analogReadMilliVolts(uint8_t pin) { return input_mv[pin & 63]; }
static uint32_t message_counts[MSG_FORCE + 1];
uint32_t Console_MessageCount(MessageType type) { return type <= MSG_FORCE ? message_counts[type] : 0; }
void Console_Print(MessageType type, const char *format, ...)
{
    if (type <= MSG_FORCE)
        ++message_counts[type];
    if (type == MSG_ERR)
        ++console_errors;
    va_list args;
    va_start(args, format);
    vsnprintf(last_message, sizeof(last_message), format, args);
    va_end(args);
    console_log += last_message;
    console_log += '\n';
}

// Dobles del restablecimiento de fábrica: registran la petición sin NVS ni reinicio.
static unsigned factory_resets = 0;
static std::string factory_key;
static bool factory_write_ok = true;
static unsigned restarts = 0;
bool persistence_reset(const char *key)
{
    ++factory_resets;
    factory_key = key ? key : "(all)";
    return factory_write_ok;
}
void system_restart() { ++restarts; }
const char *system_reset_reason_short() { return "ENCENDIDO"; }

// Doble de la tabla de capacidades: domain_capabilities.cpp usa inicializadores
// designados que MSVC no compila. Dos dominios bastan para probar la ayuda.
static DomainCapabilities fake_caps[3];
const DomainCapabilities *get_domain_capabilities(DomainType domain)
{
    for (const DomainCapabilities &caps : fake_caps)
        if (caps.domain == domain)
            return &caps;
    return nullptr;
}
static void init_fake_caps()
{
    fake_caps[0] = {};
    fake_caps[0].domain = DOMAIN_MOTOR;
    fake_caps[0].supported_params_mask = BIT64(PARAM_STATE) | BIT64(PARAM_SPEED);
    fake_caps[0].supported_cmds_mask = BIT32(EVT_START) | BIT32(EVT_STOP) | BIT32(EVT_SET) |
                                       BIT32(EVT_GET) | BIT32(EVT_SAVE);
    fake_caps[0].param_ranges[PARAM_STATE] = {0, 3, 0, true};
    fake_caps[0].param_ranges[PARAM_SPEED] = {1, 50000, 100, true};
    fake_caps[0].id_range = {0, 1, true};

    fake_caps[1] = {};
    fake_caps[1].domain = DOMAIN_CLOCK;
    fake_caps[1].supported_params_mask = BIT64(PARAM_HOUR);
    fake_caps[1].supported_cmds_mask = BIT32(EVT_SET) | BIT32(EVT_GET);
    fake_caps[1].param_ranges[PARAM_HOUR] = {0, 23, 1, true};
    fake_caps[1].id_range = {0, 0, true};

    fake_caps[2] = {};
    fake_caps[2].domain = DOMAIN_SENSOR;
    fake_caps[2].supported_params_mask = BIT64(PARAM_STATE);
    fake_caps[2].supported_cmds_mask = BIT32(EVT_GET);
    fake_caps[2].param_ranges[PARAM_STATE] = {0, 1, 0, true};
    fake_caps[2].id_range = {0, 5, true};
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
    console_log.clear();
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
        char raw[1][COMMAND_TOKEN_BUFFER_SIZE] = {};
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
        char raw[1][COMMAND_TOKEN_BUFFER_SIZE] = {};
        snprintf(raw[0], sizeof(raw[0]), "%s", text);
        Token token = {};
        check(classify_tokens(raw, 1, &token) == 1, text);
        check(token.type == TOKEN_UNKNOWN, text);
    }

    // Se conserva la clasificación de texto existente en este bloque.
    char words[3][COMMAND_TOKEN_BUFFER_SIZE] = {"OWEN", "12X", "-"};
    Token tokens[3] = {};
    check(classify_tokens(words, 3, tokens) == 0, "argumentos de texto");
    for (const Token &token : tokens)
        check(token.type == TOKEN_STRING, "texto no convertido a número");

    const char *times[] = {"32767", "32768", "60000"};
    const int32_t expected[] = {32767, 32768, 60000};
    for (unsigned i = 0; i < 3; ++i)
    {
        char raw[5][COMMAND_TOKEN_BUFFER_SIZE] = {"SET", "OUT", "1", "TIME", ""};
        snprintf(raw[4], sizeof(raw[4]), "%s", times[i]);
        Token typed[5] = {};
        Event event = {};
        check(classify_tokens(raw, 5, typed) == 0, "clasificar SET OUT TIME");
        check(evaluate_command(typed, 5, &event), "construir SET OUT TIME");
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
            tokens[1].domain = DOMAIN_MOTOR;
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

}

// Clasifica una palabra escrita en minúsculas.
static Token classify_word(const char *text)
{
    char raw[1][COMMAND_TOKEN_BUFFER_SIZE] = {};
    snprintf(raw[0], sizeof(raw[0]), "%s", text);
    for (char *c = raw[0]; *c; c++)
        if (*c >= 'A' && *c <= 'Z')
            *c = static_cast<char>(*c - 'A' + 'a');
    Token token = {};
    classify_tokens(raw, 1, &token);
    return token;
}

static void test_keywords()
{
    unsigned commands = 0;
    bool ok = true;
    for (int e = EVT_UNKNOW + 1; e < EVT_COUNT; e++)
    {
        const char *word = command_toString(static_cast<EventType>(e));
        if (!word)
            continue;
        ++commands;
        const Token t = classify_word(word);
        ok = ok && t.type == TOKEN_CMD && t.cmd == e;
    }
    check(ok && commands == 8, "cada comando se reconoce por su palabra");

    ok = true;
    for (int d = DOMAIN_UNKNOW + 1; d < DOMAIN_COUNT; d++)
    {
        if (d == DOMAIN_MENU)
            continue;
        const Token t = classify_word(domain_toString(static_cast<DomainType>(d)));
        ok = ok && t.type == TOKEN_DOMAIN && t.domain == d;
    }
    check(ok, "cada dominio se reconoce por el nombre que muestra la consola");

    ok = true;
    for (int p = PARAM_UNKNOW + 1; p < PARAM_COUNT; p++)
    {
        const Token t = classify_word(param_toString(static_cast<ParamType>(p)));
        ok = ok && t.type == TOKEN_PARAM && t.param == p;
    }
    check(ok, "cada parámetro se reconoce por el nombre que muestra la consola");

    check(classify_word("MENU").type == TOKEN_STRING && classify_word("UNKNOWN").type == TOKEN_STRING &&
              classify_word("EVT_SET").type == TOKEN_STRING,
          "MENU, UNKNOWN y nombres internos son texto libre");
    const Token counter = classify_word("count");
    check(counter.type == TOKEN_PARAM && counter.param == PARAM_COUNTER, "COUNT es PARAM_COUNTER");
    const Token out = classify_word("out");
    check(out.type == TOKEN_DOMAIN && out.domain == DOMAIN_OUTPUT, "OUT es DOMAIN_OUTPUT");
}

static void test_single_word_commands()
{
    for (EventType cmd : {EVT_START, EVT_STOP, EVT_RESET, EVT_GET, EVT_HELP})
    {
        Token token = {};
        token.type = TOKEN_CMD;
        token.cmd = cmd;
        Event event = {};
        check(evaluate_command(&token, 1, &event), "comando de una palabra aceptado");
        check(event.type == cmd && event.domain == DOMAIN_SYSTEM && event.id == 0,
              "comando de una palabra va al dominio SYSTEM");
    }

    char raw[1][COMMAND_TOKEN_BUFFER_SIZE] = {"reset"};
    Token token = {};
    check(classify_tokens(raw, 1, &token) == 0 && token.type == TOKEN_CMD &&
              token.cmd == EVT_RESET,
          "RESET reconocido sin distinguir mayúsculas");
}

// Un LED en marcha aplica al momento los cambios de TIME y DUTY, también
// desde encendido fijo (duty 100) y hacia apagado (duty 0).
static void test_led_running_reapply()
{
    LedPWM led(PIN_LED_STATUS);
    led.init();
    led.run_led(0, 0);
    led.set_time(1000);
    led.set_duty(100);
    check(led.get_duty() == 0, "configurar con el LED parado no lo enciende");
    led.start_led();
    check(led.get_duty() == 100 && led.get_time() == 0, "START con duty 100 = fijo");
    led.set_duty(50);
    check(led.get_duty() == 50 && led.get_time() == 1000, "en marcha, DUTY 50 pasa de fijo a parpadeo");
    led.set_time(400);
    check(led.get_time() == 400 && led.get_duty() == 50, "en marcha, TIME se aplica al momento");
    led.set_duty(0);
    check(led.get_duty() == 0, "en marcha, DUTY 0 apaga");
    led.set_duty(30);
    check(led.get_duty() == 0, "tras apagarse por DUTY 0, un DUTY nuevo no lo enciende sin START");
    led.start_led();
    check(led.get_duty() == 30 && led.get_time() == 400, "START reanuda con lo configurado");
    led.run_led(0, 0);
}

static void push_and_run(EventType type, DomainType domain); // más abajo, con la FSM

static void test_status_led()
{
    const StatusLedPattern idle = status_led_pattern(MS_IDLE);
    const StatusLedPattern run = status_led_pattern(MS_RUNNING);
    const StatusLedPattern fault = status_led_pattern(MS_FAULT);
    const StatusLedPattern estop = status_led_pattern(MS_ESTOP);
    check(idle.period_ms == 1000 && idle.duty == 10 && run.duty == 100 && fault.period_ms == 400 &&
              fault.duty == 50 && estop.period_ms == 150 && estop.duty == 50,
          "patrones: latido, fijo, rápido y muy rápido");

    eventQueue_init();
    machine_init();
    fake_now = 100000;
    status_led_init();
    check(pin_level[PIN_LED_STATUS] == 0, "IDLE: empieza apagado");
    fake_now += 900;
    status_led_update();
    check(pin_level[PIN_LED_STATUS] == 1, "IDLE: destello tras 900 ms");
    fake_now += 100;
    status_led_update();
    check(pin_level[PIN_LED_STATUS] == 0, "IDLE: el destello dura 100 ms");

    push_and_run(EVT_START, DOMAIN_SYSTEM);
    check(machine_get_state() == MS_RUNNING && pin_level[PIN_LED_STATUS] == 1, "RUNNING: encendido fijo");
    fake_now += 5000;
    status_led_update();
    check(pin_level[PIN_LED_STATUS] == 1, "RUNNING: sigue encendido");

    machine_raise_fault(FAULT_HW);
    check(machine_get_state() == MS_FAULT, "FAULT");
    unsigned toggles = 0;
    uint8_t last = pin_level[PIN_LED_STATUS];
    for (int i = 0; i < 100; i++) // 1 s en pasos de 10 ms
    {
        fake_now += 10;
        status_led_update();
        if (pin_level[PIN_LED_STATUS] != last)
        {
            ++toggles;
            last = pin_level[PIN_LED_STATUS];
        }
    }
    check(toggles >= 4 && toggles <= 6, "FAULT: parpadeo de 400 ms");

    machine_set_estop(true);
    toggles = 0;
    for (int i = 0; i < 100; i++)
    {
        fake_now += 10;
        status_led_update();
        if (pin_level[PIN_LED_STATUS] != last)
        {
            ++toggles;
            last = pin_level[PIN_LED_STATUS];
        }
    }
    check(machine_get_state() == MS_ESTOP && toggles >= 12 && toggles <= 14, "E-STOP: parpadeo de 150 ms");

    machine_set_estop(false);
    push_and_run(EVT_RESET, DOMAIN_SYSTEM);
    check(machine_get_state() == MS_IDLE && pin_level[PIN_LED_STATUS] == 0, "RESET: vuelve al latido");
    machine_init();
}

// Dominio de prueba para la FSM: cuenta eventos recibidos y paros seguros.
static unsigned fsm_handled = 0;
static unsigned fsm_safe_stops = 0;
static void fake_handle(const Event &) { ++fsm_handled; }
static void fake_safe_stop() { ++fsm_safe_stops; }
static bool fake_get(uint8_t id, ParamType param, int32_t *out)
{
    if (id != 1 || param != PARAM_SPEED)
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
    check(machine_get_param(DOMAIN_MOTOR, 1, PARAM_SPEED, &value) && value == 42,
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
    char raw[5][COMMAND_TOKEN_BUFFER_SIZE] = {"set", "clock", "0", "hour", "14"};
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
        char word[1][COMMAND_TOKEN_BUFFER_SIZE] = {};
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

// Avanza el reloj de 1 en 1 ms ejecutando el ciclo de sensores.
static void run_sensors(unsigned long ms)
{
    for (unsigned long i = 0; i < ms; i++)
    {
        fake_now++;
        sensor_update();
    }
}

static void test_sensors()
{
    const uint8_t LIMIT = 0, SENS2 = 1, POT = 2, AN2 = 3;
    const uint8_t limit_pin = SENSOR_TABLE[LIMIT].pin;
    const uint8_t pot_pin = SENSOR_TABLE[POT].pin;
    const uint8_t an2_pin = SENSOR_TABLE[AN2].pin;
    check(SENSOR_COUNT == 6 && !sensor_is_analog(LIMIT) && sensor_is_analog(POT), "tabla de sensores");

    fake_now = 10000;
    input_level[limit_pin] = HIGH; // activo en bajo: reposo
    input_level[SENSOR_TABLE[SENS2].pin] = HIGH;
    input_mv[pot_pin] = 1650;      // 50 %
    input_mv[an2_pin] = 2500;      // por encima de HIGH = 2000
    sensor_init();
    check(sensor_get_state(LIMIT) == 0 && sensor_get_count(LIMIT) == 0, "digital en reposo al iniciar");
    check(sensor_get_value(POT) == 50 && sensor_get_state(POT) == 0, "POT1 escala 1650 mV a 50 %");
    check(sensor_get_state(AN2) == 1 && sensor_get_count(AN2) == 0,
          "estado inicial por encima del umbral no cuenta como activación");

    // Antirrebote de 10 ms: el cambio se detecta en la primera lectura y debe
    // mantenerse 10 ms desde ahí (el estado cambia en la lectura 11).
    input_level[limit_pin] = LOW;
    run_sensors(10);
    check(sensor_get_state(LIMIT) == 0, "estable 9 ms desde la detección: todavía 0");
    run_sensors(1);
    check(sensor_get_state(LIMIT) == 1 && sensor_get_count(LIMIT) == 1, "estable 10 ms: STATE 1 y COUNT 1");

    // Rebotes al soltar: cada cambio reinicia la espera
    input_level[limit_pin] = HIGH;
    run_sensors(5);
    input_level[limit_pin] = LOW;
    run_sensors(3);
    input_level[limit_pin] = HIGH;
    run_sensors(10);
    check(sensor_get_state(LIMIT) == 1, "rebotes no cambian el estado");
    run_sensors(1);
    check(sensor_get_state(LIMIT) == 0 && sensor_get_count(LIMIT) == 1, "liberado estable: 0, el contador no baja");
    input_level[limit_pin] = LOW;
    run_sensors(11);
    check(sensor_get_count(LIMIT) == 2, "segunda activación cuenta 2");
    check(sensor_get_value(LIMIT) == 1, "VALUE de un digital es su estado");

    check(sensor_set_count(LIMIT, 0) && sensor_get_count(LIMIT) == 0, "reinicio del contador");
    check(!sensor_set_count(LIMIT, -1) && !sensor_set_count(LIMIT, SENSOR_LIMIT + 1), "contador fuera de rango");
    check(!sensor_set_low(LIMIT, 1) && !sensor_set_high(LIMIT, 1), "un digital no tiene umbrales");

    // Analógico: filtro, histéresis y contador
    input_mv[pot_pin] = 3300;
    run_sensors(20);
    const int32_t after_one = sensor_get_value(POT);
    check(after_one > 50 && after_one < 100, "una muestra mueve el valor filtrado solo en parte");
    run_sensors(1000);
    check(sensor_get_value(POT) >= 99 && sensor_get_state(POT) == 1 && sensor_get_count(POT) == 1,
          "converge a 100 % y supera HIGH = 60");
    input_mv[pot_pin] = 1650; // 50 %: entre LOW y HIGH
    run_sensors(1000);
    check(sensor_get_state(POT) == 1, "histéresis: a 50 % sigue activo");
    input_mv[pot_pin] = 1155; // 35 %: por debajo de LOW = 40
    run_sensors(1000);
    check(sensor_get_state(POT) == 0 && sensor_get_count(POT) == 1, "por debajo de LOW vuelve a 0");
    input_mv[pot_pin] = 4000;
    run_sensors(1000);
    check(sensor_get_value(POT) == 100, "valor recortado al máximo de la escala");
    check(sensor_get_mv(POT) > 3900, "mV filtrados sin recortar");

    // Umbrales
    check(!sensor_set_high(POT, 30), "HIGH por debajo de LOW rechazado");
    check(sensor_set_low(POT, 20) && sensor_set_high(POT, 30), "LOW y luego HIGH");
    check(!sensor_set_low(POT, 31), "LOW por encima de HIGH rechazado");
    check(sensor_get_low(POT) == 20 && sensor_get_high(POT) == 30, "umbrales conservados");

    // Monitor
    check(sensor_set_monitor(LIMIT, true) && sensor_get_monitor(LIMIT), "monitor activado");
    reset_console_capture();
    input_level[limit_pin] = HIGH;
    run_sensors(11);
    check(strstr(last_message, "LIMIT1 -> 0") != nullptr && console_error_count() == 0,
          "monitor imprime el cambio");
    sensor_set_monitor(LIMIT, false);
    last_message[0] = '\0';
    input_level[limit_pin] = LOW;
    run_sensors(11);
    check(sensor_get_state(LIMIT) == 1 && last_message[0] == '\0', "sin monitor no imprime");

    check(!sensor_valid(SENSOR_COUNT) && sensor_get_state(SENSOR_COUNT) == -1 &&
              !sensor_set_monitor(SENSOR_COUNT, true),
          "id inexistente");
}

static void test_sensor_domain()
{
    fake_now = 50000;
    input_mv[SENSOR_TABLE[2].pin] = 1650;
    input_mv[SENSOR_TABLE[3].pin] = 1000;
    sensor_init();
    const DomainOps *ops = domain_sensor_ops();
    check(ops && ops->handle && ops->get && !ops->safe_stop, "SENSOR registra handle y get, sin safe_stop");

    // Umbrales guardados; el de AN2 queda por debajo del LOW por defecto (1300).
    fake_config.sensor[2].low = 10;
    fake_config.sensor[2].high = 90;
    fake_config.sensor[3].low = 100;
    fake_config.sensor[3].high = 200;
    domain_sensor_init();
    int32_t value = 0;
    check(ops->get(2, PARAM_LOW, &value) && value == 10 && ops->get(2, PARAM_HIGH, &value) && value == 90,
          "umbrales de POT1 desde la configuración");
    check(ops->get(3, PARAM_LOW, &value) && value == 100 && ops->get(3, PARAM_HIGH, &value) && value == 200,
          "umbrales por debajo de los de fábrica aplicados en orden");
    check(!ops->get(0, PARAM_LOW, &value), "un digital no expone umbrales");
    check(ops->get(2, PARAM_VALUE, &value) && value == 50, "VALUE por get");

    Event evt = {};
    evt.domain = DOMAIN_SENSOR;
    evt.type = EVT_SET;
    evt.id = 0;
    evt.param = PARAM_LOW;
    evt.value = 5;
    reset_console_capture();
    machine_sensor_handle(evt);
    check(console_error_count() == 1 && strstr(last_message, "digital") != nullptr,
          "LOW en un digital informa del error");

    evt.id = 2;
    evt.param = PARAM_HIGH;
    evt.value = 5;
    reset_console_capture();
    machine_sensor_handle(evt);
    check(console_error_count() == 1 && strstr(last_message, "LOW must be <= HIGH") != nullptr,
          "HIGH por debajo de LOW informa del error");

    evt.value = 70;
    machine_sensor_handle(evt);
    config_saves = 0;
    evt.type = EVT_SAVE;
    evt.param = PARAM_UNKNOW;
    evt.value = 0;
    machine_sensor_handle(evt);
    check(fake_config.sensor[2].low == 10 && fake_config.sensor[2].high == 70 && config_saves == 1,
          "SAVE SENSOR guarda los umbrales");

    evt.type = EVT_START;
    machine_sensor_handle(evt);
    check(sensor_get_monitor(2), "START SENSOR activa el monitor");
    evt.type = EVT_STOP;
    machine_sensor_handle(evt);
    check(!sensor_get_monitor(2), "STOP SENSOR lo detiene");
}

// Ciclo completo de 1 ms: sensores (finales de carrera) y luego motores.
static void tick(unsigned long ms)
{
    for (unsigned long i = 0; i < ms; i++)
    {
        fake_now++;
        sensor_update();
        motor_update();
    }
}

static void setup_motors()
{
    fake_now = 100000;
    fake_stepper_reset();
    input_level[PIN_HOME1] = HIGH; // finales de carrera en reposo (activos en bajo)
    input_level[PIN_HOME2] = HIGH;
    sensor_init();
    motor_init();
}

static void test_motors()
{
    setup_motors();
    const uint8_t M = 0;
    check(MOTOR_COUNT == 2 && motor_valid(0) && motor_valid(1) && !motor_valid(2), "dos motores");
    check(fake_steppers[0].attached && fake_steppers[1].attached, "drivers conectados");
    check(motor_get_speed(M) == 800 && motor_get_accel(M) == 2000 && motor_get_home_dir(M) == -1,
          "valores por defecto");
    check(motor_get_state(M) == MotorState::IDLE && !motor_is_homed(M), "arranca en reposo y sin referencia");

    // Velocidad y aceleración
    check(!motor_set_speed(M, 0) && !motor_set_speed(M, MOTOR_MAX_SPEED + 1), "SPEED fuera de rango");
    check(!motor_set_accel(M, 0) && !motor_set_accel(M, MOTOR_MAX_ACCEL + 1), "ACCEL fuera de rango");
    check(motor_set_speed(M, 1200) && motor_set_accel(M, 3000), "SPEED y ACCEL válidos");

    // Movimiento absoluto
    check(motor_move_to(M, 500) && motor_get_state(M) == MotorState::MOVING, "POS 500 en marcha");
    check(fake_steppers[M].target == 500 && fake_steppers[M].speed == 1200 && fake_steppers[M].accel == 3000,
          "destino, velocidad y aceleración aplicados");
    fake_stepper_finish(M);
    tick(1);
    check(motor_get_state(M) == MotorState::IDLE && motor_get_position(M) == 500, "llega a 500 y queda en reposo");
    check(!motor_move_to(M, MOTOR_POS_LIMIT + 1) && !motor_move_to(M, -MOTOR_POS_LIMIT - 1), "POS fuera de rango");

    // Movimiento relativo encadenado: se suma al destino en curso
    check(motor_move(M, -200) && fake_steppers[M].target == 300, "MOVE -200 desde 500");
    check(motor_move(M, 100) && fake_steppers[M].target == 400, "MOVE +100 encadenado al destino 300");
    fake_stepper_finish(M);
    tick(1);
    check(motor_get_position(M) == 400, "posición final 400");

    // Giro continuo y parada con rampa
    check(motor_run(M, 1) && motor_get_state(M) == MotorState::RUNNING && fake_steppers[M].run_dir == 1,
          "RUN 1 gira hacia +");
    check(!motor_run(M, 2), "RUN fuera de -1..1");
    check(motor_run(M, 0) && fake_steppers[M].decel_stops == 1, "RUN 0 para con rampa");
    tick(1);
    check(motor_get_state(M) == MotorState::IDLE, "tras la rampa, reposo");

    // Protección de fin de recorrido (final de carrera en dirección -1)
    check(motor_run(M, -1), "RUN -1 hacia el final de carrera");
    input_level[PIN_HOME1] = LOW;
    tick(5); // antirrebote de 3 ms
    check(motor_limit_active(M), "final de carrera activo");
    check(motor_get_state(M) == MotorState::IDLE && fake_steppers[M].force_stops == 1,
          "parada en seco al llegar al final de carrera");
    check(!motor_run(M, -1) && !motor_move(M, -10), "no se puede seguir hacia el final de carrera");
    check(motor_move(M, 50) && motor_get_state(M) == MotorState::MOVING, "alejarse está permitido");
    fake_stepper_finish(M);
    tick(1);

    // Homing con el final de carrera ya activo: origen inmediato
    check(motor_home(M, -1) && motor_is_homed(M) && motor_get_position(M) == 0, "ya sobre el final: POS 0");

    // Homing completo: velocidad limitada y origen al encontrar el final
    input_level[PIN_HOME1] = HIGH;
    tick(5);
    check(motor_move_to(M, 3000), "alejarse antes del homing");
    fake_stepper_finish(M);
    tick(1);
    check(motor_set_speed(M, 5000), "SPEED 5000");
    check(motor_home(M, -1) && motor_get_state(M) == MotorState::HOMING && !motor_is_homed(M),
          "HOME -1 en marcha, sin referencia");
    check(fake_steppers[M].speed == MOTOR_HOME_MAX_SPEED, "homing limitado a MOTOR_HOME_MAX_SPEED");
    check(fake_steppers[M].target == 3000 - MOTOR_HOME_MAX_STEPS, "homing con recorrido máximo");
    check(!motor_move(M, 10) && !motor_run(M, 1) && !motor_home(M, -1), "durante el homing no se aceptan movimientos");
    fake_stepper_advance(M, 1000);
    input_level[PIN_HOME1] = LOW;
    tick(5);
    check(motor_get_state(M) == MotorState::IDLE && motor_is_homed(M) && motor_get_position(M) == 0,
          "final encontrado: POS 0 y con referencia");
    check(fake_steppers[M].speed == 5000, "tras el homing se restaura la velocidad");

    // Homing fallido: recorre el máximo sin encontrar el final
    input_level[PIN_HOME1] = HIGH;
    tick(5);
    check(motor_move_to(M, 100), "alejarse");
    fake_stepper_finish(M);
    tick(1);
    reset_console_capture();
    check(motor_home(M, -1), "HOME -1");
    fake_stepper_finish(M);
    tick(1);
    check(motor_get_state(M) == MotorState::IDLE && !motor_is_homed(M) && console_error_count() == 1,
          "homing sin final de carrera: error y sin referencia");
    check(!motor_home(M, 0) && !motor_home(M, 2), "HOME solo admite +1 / -1");

    // Homing hacia +1 cambia la dirección protegida
    check(motor_home(M, 1) && motor_get_home_dir(M) == 1, "HOME 1 guarda la dirección");
    check(motor_stop(M) && motor_get_state(M) == MotorState::IDLE && !motor_is_homed(M),
          "STOP aborta el homing y deja el motor sin referencia");

    // Origen manual
    check(motor_set_origin(M, 1234) && motor_get_position(M) == 1234 && motor_is_homed(M), "ORIGIN 1234");
    check(motor_move_to(M, 2000) && !motor_set_origin(M, 0), "ORIGIN rechazado en marcha");

    // Estado seguro: los dos motores en seco
    check(motor_run(1, 1), "MOTOR 1 en marcha");
    const unsigned stops0 = fake_steppers[0].force_stops, stops1 = fake_steppers[1].force_stops;
    motor_stop_all();
    check(fake_steppers[0].force_stops == stops0 + 1 && fake_steppers[1].force_stops == stops1 + 1 &&
              motor_get_state(0) == MotorState::IDLE && motor_get_state(1) == MotorState::IDLE,
          "stop_all detiene en seco los dos motores");

    check(!motor_move(2, 10) && !motor_home(2, 1) && motor_get_position(2) == 0, "id inexistente");
}

static void test_motor_domain()
{
    setup_motors();
    const DomainOps *ops = domain_motor_ops();
    check(ops && ops->handle && ops->get && ops->safe_stop, "MOTOR registra handle, get y safe_stop");

    fake_config.motor[1].speed = 1500;
    fake_config.motor[1].accel = 4000;
    fake_config.motor[1].home_dir = 1;
    fake_config.motor[0].speed = 800;
    fake_config.motor[0].accel = 2000;
    fake_config.motor[0].home_dir = -1;
    domain_motor_init();
    int32_t value = 0;
    check(ops->get(1, PARAM_SPEED, &value) && value == 1500, "SPEED de arranque desde la configuración");
    check(ops->get(1, PARAM_ACCEL, &value) && value == 4000, "ACCEL de arranque");
    check(ops->get(1, PARAM_HOME, &value) && value == 1, "dirección de homing de arranque");

    Event evt = {};
    evt.domain = DOMAIN_MOTOR;
    evt.type = EVT_SET;
    evt.id = 1;
    evt.param = PARAM_POS;
    evt.value = -700;
    machine_motor_handle(evt);
    check(fake_steppers[1].target == -700 && ops->get(1, PARAM_STATE, &value) &&
              value == static_cast<int32_t>(MotorState::MOVING),
          "SET MOTOR 1 POS -700");

    evt.type = EVT_STOP;
    evt.param = PARAM_UNKNOW;
    evt.value = 0;
    machine_motor_handle(evt);
    tick(1);
    check(motor_get_state(1) == MotorState::IDLE, "STOP MOTOR 1");

    evt.type = EVT_START;
    machine_motor_handle(evt);
    check(motor_get_state(1) == MotorState::RUNNING && fake_steppers[1].run_dir == 1, "START MOTOR gira hacia +");
    ops->safe_stop();
    check(motor_get_state(1) == MotorState::IDLE, "safe_stop detiene los motores");

    evt.type = EVT_SET;
    evt.param = PARAM_SPEED;
    evt.value = 2500;
    machine_motor_handle(evt);
    config_saves = 0;
    evt.type = EVT_SAVE;
    evt.param = PARAM_UNKNOW;
    evt.value = 0;
    machine_motor_handle(evt);
    check(fake_config.motor[1].speed == 2500 && fake_config.motor[1].accel == 4000 &&
              fake_config.motor[1].home_dir == 1 && config_saves == 1,
          "SAVE MOTOR guarda SPEED, ACCEL y dirección de homing");

    reset_console_capture();
    evt.type = EVT_SET;
    evt.param = PARAM_STATE;
    evt.value = 1;
    machine_motor_handle(evt);
    check(console_error_count() == 1, "STATE es de solo lectura");
}

static bool logged(const char *text)
{
    return console_log.find(text) != std::string::npos;
}

static void test_help()
{
    init_fake_caps();

    // Lenguaje: HELP y HELP <DOMAIN>
    char raw[2][COMMAND_TOKEN_BUFFER_SIZE] = {"help", "motor"};
    Token tokens[2] = {};
    check(classify_tokens(raw, 2, tokens) == 0 && tokens[0].type == TOKEN_CMD &&
              tokens[0].cmd == EVT_HELP && tokens[1].type == TOKEN_DOMAIN,
          "HELP reconocido sin distinguir mayúsculas");
    Event event = {};
    check(evaluate_command(tokens, 2, &event) && event.type == EVT_HELP &&
              event.domain == DOMAIN_MOTOR && event.id == 0,
          "HELP MOTOR: dominio sin id");
    tokens[0].cmd = EVT_GET;
    check(!evaluate_command(tokens, 2, &event), "solo HELP admite dominio sin id");
    tokens[0].cmd = EVT_HELP;
    tokens[1] = {};
    tokens[1].type = TOKEN_NUMBER;
    check(!evaluate_command(tokens, 2, &event), "HELP seguido de un número: error de sintaxis");

    // Resumen general: comandos e ids desde la tabla de capacidades
    reset_console_capture();
    command_help_print(DOMAIN_SYSTEM);
    check(logged("SET applies now; SAVE <DOMAIN> <id> keeps it after reboot"), "HELP: explica SAVE");
    check(logged("Syntax: CMD DOMAIN id [PARAM] [value]") && logged("RESET") && logged("HELP [DOMAIN]"),
          "HELP: sintaxis y comandos globales");
    check(logged("  MOTOR   0..1   START STOP SET GET SAVE  stepper motors"),
          "HELP: ids y comandos de MOTOR");
    check(logged("  CLOCK   0      SET GET "), "HELP: CLOCK con un único id y sus comandos");
    check(!logged("SPLASH") && console_error_count() == 0, "HELP: dominios sin capacidades se omiten");

    // Detalle de un dominio
    reset_console_capture();
    command_help_print(DOMAIN_MOTOR);
    check(logged("MOTOR 0..1: stepper motors") && logged("  commands: START STOP SET GET SAVE"),
          "HELP MOTOR: cabecera y comandos");
    check(logged("    STATE   0..3 (read-only)") && logged("    SPEED   1..50000\n"),
          "HELP MOTOR: rangos y parámetros de solo lectura");
    check(!logged("    ACCEL   "), "HELP MOTOR: solo los parámetros de la tabla");
    check(logged("  examples:") && logged("SET MOTOR 0 MOVE 200"), "HELP MOTOR: ejemplos");
    check(logged("  keep after reboot:\n    SAVE MOTOR <id>    stores SPEED, ACCEL and HOME dir"),
          "HELP MOTOR: cómo guardar");

    reset_console_capture();
    command_help_print(DOMAIN_MENU);
    check(console_error_count() == 1 && logged("No help for MENU"), "HELP de un dominio sin ayuda");

    // La ayuda se atiende también en FAULT y no cambia el estado
    eventQueue_init();
    machine_init();
    machine_raise_fault(FAULT_HW);
    reset_console_capture();
    push_and_run(EVT_HELP, DOMAIN_SYSTEM);
    check(machine_get_state() == MS_FAULT && !logged("Blocked") && logged("Syntax:"),
          "HELP permitido en FAULT");
    machine_init();
}

// Direcciones I2C que "responden" en cada caso de prueba.
static uint8_t present[4];
static bool fake_probe(uint8_t address)
{
    for (uint8_t a : present)
        if (a && a == address)
            return true;
    return false;
}
static DisplaySelection select_with(DisplayKind configured, std::initializer_list<uint8_t> addresses)
{
    memset(present, 0, sizeof(present));
    size_t i = 0;
    for (uint8_t a : addresses)
        present[i++] = a;
    return display_select(configured, DisplayKind::OLED_SH1106, fake_probe);
}

static void test_display_select()
{
    DisplaySelection s = select_with(DisplayKind::AUTO, {0x3C, 0x68});
    check(s.kind == DisplayKind::OLED_SH1106 && s.address == 0x3C, "AUTO: OLED en 0x3C (con el RTC en 0x68)");
    s = select_with(DisplayKind::AUTO, {0x3D});
    check(s.kind == DisplayKind::OLED_SH1106 && s.address == 0x3D, "AUTO: OLED en 0x3D");
    s = select_with(DisplayKind::AUTO, {0x27, 0x68});
    check(s.kind == DisplayKind::LCD_2004 && s.address == 0x27, "AUTO: LCD en 0x27");
    s = select_with(DisplayKind::AUTO, {0x3F});
    check(s.kind == DisplayKind::LCD_2004 && s.address == 0x3F, "AUTO: LCD en 0x3F");
    s = select_with(DisplayKind::AUTO, {0x27, 0x3C});
    check(s.kind == DisplayKind::OLED_SH1106 && s.address == 0x3C, "AUTO: con las dos, la OLED");
    s = select_with(DisplayKind::AUTO, {0x68});
    check(s.kind == DisplayKind::NONE && s.address == 0, "AUTO: ninguna pantalla");

    s = select_with(DisplayKind::LCD_2004, {0x3C, 0x3F});
    check(s.kind == DisplayKind::LCD_2004 && s.address == 0x3F, "LCD fijada: busca su dirección");
    s = select_with(DisplayKind::LCD_2004, {});
    check(s.kind == DisplayKind::LCD_2004 && s.address == 0x27, "LCD fijada sin respuesta: 0x27");
    s = select_with(DisplayKind::OLED_SSD1306, {0x3D});
    check(s.kind == DisplayKind::OLED_SSD1306 && s.address == 0x3D, "OLED SSD1306 fijada");
    memset(present, 0, sizeof(present));
    present[0] = 0x3C;
    s = display_select(DisplayKind::AUTO, DisplayKind::LCD_2004, fake_probe);
    check(s.kind == DisplayKind::OLED_SH1106, "controlador OLED inválido: SH1106");
}

static void test_menu_format()
{
    char line[21];
    menu_format_value_line(line, sizeof(line), "Time", 500, "ms");
    check(strcmp(line, "Time    =   500 ms") == 0, "valor con unidad: etiqueta a 8 y valor a 6");
    menu_format_value_line(line, sizeof(line), "Speed", 800, nullptr);
    check(strcmp(line, "Speed   =   800") == 0, "valor sin unidad");
    menu_format_value_line(line, sizeof(line), "Relay1 pulse", 200, "ms");
    check(strcmp(line, "Relay1 p=   200 ms") == 0, "etiqueta larga recortada a 8");

    menu_format_value_line(line, sizeof(line), "Pos", -10000000L, "");
    check(strcmp(line, "Pos     =-10000000") == 0 && strlen(line) <= MENU_TEXT_WIDTH,
          "número largo completo");
    menu_format_value_line(line, sizeof(line), "Position", -10000000L, "mm");
    check(strcmp(line, "Positi=-10000000 mm") == 0 && strlen(line) == MENU_TEXT_WIDTH,
          "si no cabe se acorta la etiqueta, nunca el valor");

    char small[8];
    menu_format_value_line(small, sizeof(small), "Time", 500, "ms");
    check(strcmp(small, "Time   ") == 0, "destino pequeño: recorte sin desbordar");
}

static void test_splash_module()
{
    splash_configure("Linea A", "123456789012345678901234", 1500);
    splash_start(1000);
    check(splash_active(1000) && splash_active(2499), "pantalla inicial durante TIME ms");
    check(!splash_active(2500) && !splash_active(1000), "termina al cumplirse TIME y no vuelve");

    MenuView view;
    splash_render(&view);
    check(view.count == 4 && !view.show_cursor && view.lines[0][0] == '\0' && view.lines[3][0] == '\0',
          "pantalla inicial: cuatro filas sin cursor");
    check(strcmp(view.lines[1], "Linea A") == 0 && strcmp(view.lines[2], "12345678901234567890") == 0,
          "líneas en las filas centrales, recortadas a 20 caracteres");

    splash_start(0xFFFFFF00UL);
    check(splash_active(0x000000F0UL), "cuenta bien al desbordar millis()");
    splash_finish();
    check(!splash_active(0x000000F0UL), "una tecla o un cambio de estado la terminan");

    splash_configure("", "", 0);
    splash_start(0);
    check(!splash_active(0), "TIME 0: sin pantalla inicial");
    splash_configure("a", "b", 60000);
    splash_start(0);
    check(splash_active(SPLASH_MAX_TIME_MS - 1) && !splash_active(SPLASH_MAX_TIME_MS),
          "tiempo limitado al máximo");
}

static void test_splash_language()
{
    char raw[5][COMMAND_TOKEN_BUFFER_SIZE] = {"set", "splash", "0", "line1", "Hola"};
    Token tokens[5] = {};
    Event event = {};
    check(classify_tokens(raw, 5, tokens) == 0 && evaluate_command(tokens, 5, &event) &&
              event.type == EVT_SET && event.domain == DOMAIN_SPLASH && event.param == PARAM_LINE1 &&
              strcmp(event.val_string, "Hola") == 0,
          "SET SPLASH 0 LINE1 texto: texto como último token");

    strcpy(raw[4], "2026");
    check(classify_tokens(raw, 5, tokens) == 0 && evaluate_command(tokens, 5, &event) &&
              event.value == 2026 && strcmp(event.val_string, "2026") == 0,
          "un número sirve también como texto");

    strcpy(raw[3], "time");
    strcpy(raw[4], "1500");
    check(classify_tokens(raw, 5, tokens) == 0 && evaluate_command(tokens, 5, &event) &&
              event.param == PARAM_TIME && event.value == 1500,
          "SET SPLASH 0 TIME numérico");
}

static void test_splash_domain()
{
    fake_config = {};
    config_saves = 0;
    utils_strcopy_safe(fake_config.splash.line1, "Firmware V100", sizeof(fake_config.splash.line1));
    utils_strcopy_safe(fake_config.splash.line2, "Iniciando...", sizeof(fake_config.splash.line2));
    fake_config.splash.time_ms = 2000;
    reset_console_capture();
    domain_splash_init();
    splash_start(0);
    check(splash_active(1999) && !splash_active(2000) && console_error_count() == 0,
          "init aplica la configuración guardada");

    Event evt = {};
    evt.domain = DOMAIN_SPLASH;
    evt.type = EVT_SET;
    evt.param = PARAM_LINE1;
    strcpy(evt.val_string, "Linea A");
    reset_console_capture();
    machine_splash_handle(evt);
    check(strcmp(fake_config.splash.line1, "Linea A") == 0 && config_saves == 1 &&
              strcmp(last_message, "SPLASH 0 LINE1=\"Linea A\"") == 0,
          "SET LINE1 se guarda al momento y responde");
    MenuView view;
    splash_render(&view);
    check(strcmp(view.lines[1], "Linea A") == 0, "SET LINE1 actualiza el contenido");

    evt.param = PARAM_LINE2;
    evt.val_string[0] = '\0';
    machine_splash_handle(evt);
    check(fake_config.splash.line2[0] == '\0' && config_saves == 2, "SET LINE2 \"\": línea vacía");

    strcpy(evt.val_string, "Ca\xC3\xB1o");
    reset_console_capture();
    machine_splash_handle(evt);
    check(console_error_count() == 1 && fake_config.splash.line2[0] == '\0' && config_saves == 2,
          "texto no ASCII rechazado");

    strcpy(evt.val_string, "123456789012345678901");
    reset_console_capture();
    machine_splash_handle(evt);
    check(console_error_count() == 1 && config_saves == 2, "más de 20 caracteres rechazado");

    evt.param = PARAM_TIME;
    evt.value = 3000;
    machine_splash_handle(evt);
    check(fake_config.splash.time_ms == 3000 && config_saves == 3, "SET TIME");
    evt.value = SPLASH_MAX_TIME_MS + 1;
    reset_console_capture();
    machine_splash_handle(evt);
    check(console_error_count() == 1 && fake_config.splash.time_ms == 3000, "TIME fuera de rango rechazado");

    evt.type = EVT_GET;
    evt.param = PARAM_UNKNOW;
    machine_splash_handle(evt);
    check(strcmp(last_message, "SPLASH LINE1=\"Linea A\" LINE2=\"\" TIME=3000") == 0, "GET SPLASH 0");
    evt.param = PARAM_LINE1;
    machine_splash_handle(evt);
    check(strcmp(last_message, "SPLASH 0 LINE1=\"Linea A\"") == 0, "GET SPLASH 0 LINE1");

    const DomainOps *ops = domain_splash_ops();
    int32_t value = 0;
    check(ops->get(0, PARAM_TIME, &value) && value == 3000 && !ops->get(0, PARAM_LINE1, &value) &&
              !ops->safe_stop,
          "GET SPLASH 0 TIME por el núcleo; sin safe_stop");

    evt.type = EVT_START;
    reset_console_capture();
    machine_splash_handle(evt);
    check(console_error_count() == 1, "SPLASH solo admite SET y GET");

    fake_config.splash.time_ms = 60000;
    reset_console_capture();
    domain_splash_init();
    check(console_error_count() == 1 && fake_config.splash.time_ms == 2000 &&
              strcmp(fake_config.splash.line1, "Firmware V100") == 0,
          "configuración guardada inválida: valores por defecto");
}

static void test_factory()
{
    // Lenguaje: FACTORY y FACTORY <DOMAIN>
    char raw[2][COMMAND_TOKEN_BUFFER_SIZE] = {"factory", "motor"};
    Token tokens[2] = {};
    Event event = {};
    check(classify_tokens(raw, 2, tokens) == 0 && tokens[0].cmd == EVT_FACTORY &&
              evaluate_command(tokens, 1, &event) && event.type == EVT_FACTORY && event.domain == DOMAIN_SYSTEM,
          "FACTORY: comando global");
    check(evaluate_command(tokens, 2, &event) && event.type == EVT_FACTORY && event.domain == DOMAIN_MOTOR,
          "FACTORY MOTOR: dominio sin id");

    eventQueue_init();
    machine_init();
    machine_register_domain(DOMAIN_MOTOR, &FAKE_OPS);
    machine_set_factory_handler(domain_factory_request);
    factory_resets = restarts = fsm_safe_stops = 0;
    factory_write_ok = true;
    fake_now = 50000;

    // Hay que repetirlo para confirmar
    reset_console_capture();
    push_and_run(EVT_FACTORY, DOMAIN_SYSTEM);
    check(factory_resets == 0 && restarts == 0 && fsm_safe_stops == 0 && logged("Repeat within 10 s"),
          "FACTORY pide confirmación y no borra nada");
    fake_now += FACTORY_CONFIRM_MS;
    push_and_run(EVT_FACTORY, DOMAIN_SYSTEM);
    // fsm_safe_stops cuenta cada dominio registrado con FAKE_OPS (puede haber varios)
    check(factory_resets == 1 && factory_key == "(all)" && fsm_safe_stops > 0 && restarts == 1 &&
              logged("FACTORY ALL: defaults restored, restarting"),
          "FACTORY repetido a tiempo: paro seguro, valores por defecto y reinicio");

    // Fuera de plazo: vuelve a pedir confirmación
    factory_resets = restarts = 0;
    push_and_run(EVT_FACTORY, DOMAIN_SYSTEM);
    fake_now += FACTORY_CONFIRM_MS + 1;
    push_and_run(EVT_FACTORY, DOMAIN_SYSTEM);
    check(factory_resets == 0 && restarts == 0, "confirmación fuera de plazo: no se ejecuta");
    push_and_run(EVT_FACTORY, DOMAIN_SYSTEM);
    check(factory_resets == 1, "la segunda petición rearma el plazo");

    // Un dominio: su sección; otro dominio no confirma el anterior
    factory_resets = restarts = 0;
    push_and_run(EVT_FACTORY, DOMAIN_MOTOR);
    push_and_run(EVT_FACTORY, DOMAIN_SPLASH);
    check(factory_resets == 0, "confirmar con otro dominio no ejecuta el primero");
    push_and_run(EVT_FACTORY, DOMAIN_SPLASH);
    check(factory_resets == 1 && factory_key == "splash" && restarts == 1, "FACTORY SPLASH: solo su sección");

    // Dominios sin configuración guardada
    reset_console_capture();
    push_and_run(EVT_FACTORY, DOMAIN_CLOCK);
    check(console_error_count() == 1 && logged("CLOCK has no stored config"), "FACTORY CLOCK rechazado");

    // Fallo de escritura: no reinicia
    factory_resets = restarts = 0;
    factory_write_ok = false;
    reset_console_capture();
    push_and_run(EVT_FACTORY, DOMAIN_MOTOR);
    push_and_run(EVT_FACTORY, DOMAIN_MOTOR);
    check(factory_resets == 1 && factory_key == "motor" && restarts == 0 && console_error_count() == 1,
          "escritura fallida: aviso y sin reinicio");
    factory_write_ok = true;

    // Estados: rechazado en RUNNING, admitido en FAULT
    factory_resets = 0;
    push_and_run(EVT_START, DOMAIN_SYSTEM);
    reset_console_capture();
    push_and_run(EVT_FACTORY, DOMAIN_SYSTEM);
    push_and_run(EVT_FACTORY, DOMAIN_SYSTEM);
    check(machine_get_state() == MS_RUNNING && factory_resets == 0 && console_error_count() == 2,
          "FACTORY rechazado en RUNNING");
    machine_raise_fault(FAULT_STORAGE);
    push_and_run(EVT_FACTORY, DOMAIN_SYSTEM);
    push_and_run(EVT_FACTORY, DOMAIN_SYSTEM);
    check(machine_get_state() == MS_FAULT && factory_resets == 1, "FACTORY admitido en FAULT");

    machine_set_factory_handler(nullptr);
    machine_init();
}

// Dominio que siempre informa de un error (para el resultado CMD_ERROR).
static void error_handle(const Event &) { Console_Print(MSG_ERR, "fallo simulado"); }
static const DomainOps ERROR_OPS = {error_handle, nullptr, nullptr};

static unsigned command_calls = 0;
static CommandResult last_result = CMD_OK;
static EventSource last_source = EVT_SRC_INTERNAL;
static void record_command(const Event &evt, CommandResult result)
{
    ++command_calls;
    last_result = result;
    last_source = evt.source;
}

static void run_command(EventType type, DomainType domain, EventSource source, uint8_t id = 0,
                        ParamType param = PARAM_UNKNOW)
{
    Event evt = {};
    evt.type = type;
    evt.domain = domain;
    evt.id = id;
    evt.param = param;
    evt.source = source;
    eventQueue_push(evt);
    machine_update();
}

static void test_command_results()
{
    eventQueue_init();
    machine_init();
    machine_register_domain(DOMAIN_MOTOR, &FAKE_OPS);
    machine_register_domain(DOMAIN_CUSTOM, &ERROR_OPS);
    static bool listening = false; // los oyentes no se pueden quitar: registrar una vez
    if (!listening)
        listening = machine_add_command_listener(record_command);
    command_calls = 0;

    // Consola: "OK" solo si el comando no respondió nada
    reset_console_capture();
    run_command(EVT_SET, DOMAIN_MOTOR, EVT_SRC_SERIAL);
    check(console_log == "OK\n" && command_calls == 1 && last_result == CMD_OK &&
              last_source == EVT_SRC_SERIAL,
          "comando de consola sin respuesta: OK");
    reset_console_capture();
    run_command(EVT_SET, DOMAIN_MOTOR, EVT_SRC_NET);
    check(console_log == "OK\n" && last_source == EVT_SRC_NET, "consola por red: también OK");
    reset_console_capture();
    run_command(EVT_GET, DOMAIN_MOTOR, EVT_SRC_SERIAL, 1, PARAM_SPEED);
    check(console_log == "MOTOR 1 SPEED=42\n" && last_result == CMD_OK, "un GET responde su valor, sin OK");
    reset_console_capture();
    run_command(EVT_SET, DOMAIN_CUSTOM, EVT_SRC_SERIAL);
    check(!logged("OK") && console_error_count() == 1 && last_result == CMD_ERROR,
          "error del dominio: CMD_ERROR y sin OK");
    reset_console_capture();
    run_command(EVT_START, DOMAIN_SYSTEM, EVT_SRC_SERIAL);
    check(logged("OK") && machine_get_state() == MS_RUNNING, "START global: OK tras el cambio de estado");
    run_command(EVT_STOP, DOMAIN_SYSTEM, EVT_SRC_INTERNAL);

    // Otros orígenes: sin OK por consola, pero con resultado para la UI
    reset_console_capture();
    run_command(EVT_SET, DOMAIN_MOTOR, EVT_SRC_UI);
    check(console_log.empty() && last_result == CMD_OK && last_source == EVT_SRC_UI,
          "comando del menú: sin OK por consola");
    reset_console_capture();
    run_command(EVT_SET, DOMAIN_MOTOR, EVT_SRC_INTERNAL);
    check(console_log.empty(), "evento interno: sin OK");

    // Bloqueado por el estado
    machine_raise_fault(FAULT_HW);
    reset_console_capture();
    run_command(EVT_SET, DOMAIN_MOTOR, EVT_SRC_UI);
    check(last_result == CMD_BLOCKED && !logged("OK") && logged("Blocked in FAULT"),
          "comando bloqueado en FAULT: CMD_BLOCKED");

    // Las teclas no son comandos
    const unsigned calls = command_calls;
    run_command(EVT_KEY_PRESS, DOMAIN_MENU, EVT_SRC_UI);
    check(command_calls == calls, "las teclas no notifican resultado");

    machine_init();
}

// --- Recetas ---------------------------------------------------------------

static void test_recipe_parse()
{
    init_fake_caps();
    RecipeStep step;
    check(recipe_parse_step("WAIT 500", &step) == STEP_WAIT_TIME && step.value == 500, "WAIT <ms>");
    check(recipe_parse_step("wait sensor 2 1", &step) == STEP_WAIT_SENSOR && step.id == 2 && step.value == 1,
          "WAIT SENSOR <id> <estado>, sin distinguir mayúsculas");
    check(recipe_parse_step("WAIT MOTOR 1", &step) == STEP_WAIT_MOTOR && step.id == 1, "WAIT MOTOR <id>");
    check(recipe_parse_step("SET OUT 0 STATE 1", &step) == STEP_COMMAND, "comando de consola");

    reset_console_capture();
    const char *bad[] = {"WAIT", "WAIT -1", "WAIT 3600001", "WAIT SENSOR 9 1", "WAIT SENSOR 0 2",
                         "WAIT MOTOR 2", "WAIT MOTOR 0 5", "START", "STOP", "START RECIPE 1", "HELP",
                         "FACTORY MOTOR", "NADA 1 2", ""};
    bool all_rejected = true;
    for (const char *text : bad)
        all_rejected = all_rejected && recipe_parse_step(text, &step) == STEP_INVALID;
    check(all_rejected && console_error_count() >= 13, "pasos inválidos rechazados con su motivo");
}

static Event recipe_event(EventType type, uint8_t id, ParamType param = PARAM_UNKNOW, int32_t value = 0,
                          const char *text = "")
{
    Event evt = {};
    evt.type = type;
    evt.domain = DOMAIN_RECIPE;
    evt.id = id;
    evt.param = param;
    evt.value = value;
    snprintf(evt.val_string, sizeof(evt.val_string), "%s", text);
    return evt;
}

static void recipe_once()
{
    static bool ready = false;
    if (!ready)
    {
        domain_recipe_init(); // suscribe el ejecutor a la FSM (una sola vez)
        ready = true;
    }
}

static void test_recipe_edit()
{
    init_fake_caps();
    recipe_once();
    fake_config.recipe[1] = {};
    fake_config.recipe[1].cycles = 1;
    config_saves = 0;

    machine_recipe_handle(recipe_event(EVT_SET, 1, PARAM_ADD, 0, "SET OUT 0 STATE 1"));
    machine_recipe_handle(recipe_event(EVT_SET, 1, PARAM_ADD, 0, "WAIT 100"));
    machine_recipe_handle(recipe_event(EVT_SET, 1, PARAM_ADD, 0, "SET OUT 0 STATE 0"));
    const RecipeConfig &r = fake_config.recipe[1];
    check(r.count == 3 && strcmp(r.steps[1], "WAIT 100") == 0, "ADD añade al final");

    machine_recipe_handle(recipe_event(EVT_SET, 1, PARAM_INSERT, 1, "WAIT SENSOR 0 1"));
    check(r.count == 4 && strcmp(r.steps[0], "WAIT SENSOR 0 1") == 0 && strcmp(r.steps[1], "SET OUT 0 STATE 1") == 0,
          "INSERT desplaza los pasos siguientes");
    machine_recipe_handle(recipe_event(EVT_SET, 1, PARAM_STEP, 3, "WAIT 250"));
    check(strcmp(r.steps[2], "WAIT 250") == 0 && r.count == 4, "STEP sustituye un paso");
    machine_recipe_handle(recipe_event(EVT_SET, 1, PARAM_DELETE, 1));
    check(r.count == 3 && strcmp(r.steps[0], "SET OUT 0 STATE 1") == 0 && r.steps[3][0] == '\0',
          "DELETE quita el paso y compacta");

    reset_console_capture();
    machine_recipe_handle(recipe_event(EVT_SET, 1, PARAM_ADD, 0, "WAIT MOTOR 7"));
    machine_recipe_handle(recipe_event(EVT_SET, 1, PARAM_STEP, 9, "WAIT 1"));
    machine_recipe_handle(recipe_event(EVT_SET, 1, PARAM_INSERT, 5, "WAIT 1"));
    machine_recipe_handle(recipe_event(EVT_SET, 1, PARAM_DELETE, 4));
    machine_recipe_handle(recipe_event(EVT_SET, 1, PARAM_STATE, 1));
    check(r.count == 3 && console_error_count() == 5, "ediciones inválidas rechazadas sin cambios");

    machine_recipe_handle(recipe_event(EVT_SET, 1, PARAM_CYCLES, 5));
    reset_console_capture();
    machine_recipe_handle(recipe_event(EVT_GET, 1));
    check(logged("RECIPE 1 STEPS=3 CYCLES=5 UNSAVED") && logged("RECIPE 1  2: WAIT 250"), "GET lista los pasos");
    machine_recipe_handle(recipe_event(EVT_SAVE, 1));
    reset_console_capture();
    machine_recipe_handle(recipe_event(EVT_GET, 1));
    check(config_saves == 1 && !logged("UNSAVED"), "SAVE guarda la receta");

    for (int i = 0; i < CONFIG_RECIPE_STEPS; i++)
        machine_recipe_handle(recipe_event(EVT_SET, 1, PARAM_ADD, 0, "WAIT 1"));
    check(r.count == CONFIG_RECIPE_STEPS, "máximo de pasos");
    machine_recipe_handle(recipe_event(EVT_SET, 1, PARAM_DELETE, 0));
    check(r.count == 0, "DELETE 0 vacía la receta");
}

// Dominios simulados para las esperas: estado de sensores y motores a mano.
static int32_t sim_sensor[6];
static int32_t sim_motor[2];
static void sim_handle(const Event &) {}
static bool sim_sensor_get(uint8_t id, ParamType p, int32_t *out)
{
    if (p != PARAM_STATE || id >= 6)
        return false;
    *out = sim_sensor[id];
    return true;
}
static bool sim_motor_get(uint8_t id, ParamType p, int32_t *out)
{
    if (p != PARAM_STATE || id >= 2)
        return false;
    *out = sim_motor[id];
    return true;
}
static const DomainOps SIM_SENSOR_OPS = {sim_handle, sim_sensor_get, nullptr};
static const DomainOps SIM_MOTOR_OPS = {sim_handle, sim_motor_get, nullptr};

static void recipe_loop(int times = 1)
{
    for (int i = 0; i < times; i++)
    {
        recipe_runner_update();
        machine_update();
    }
}

static int32_t out0_state()
{
    int32_t v = -1;
    machine_get_param(DOMAIN_OUTPUT, 0, PARAM_STATE, &v);
    return v;
}

static void put_recipe(uint8_t id, std::initializer_list<const char *> steps, uint16_t cycles)
{
    RecipeConfig &r = fake_config.recipe[id];
    r = {};
    for (const char *s : steps)
        snprintf(r.steps[r.count++], CONFIG_RECIPE_STEP_LEN, "%s", s);
    r.cycles = cycles;
}

static void test_recipe_run()
{
    init_fake_caps();
    recipe_once();
    eventQueue_init();
    machine_init();
    output_init();
    machine_register_domain(DOMAIN_OUTPUT, domain_output_ops());
    machine_register_domain(DOMAIN_SENSOR, &SIM_SENSOR_OPS);
    machine_register_domain(DOMAIN_MOTOR, &SIM_MOTOR_OPS);
    machine_register_domain(DOMAIN_RECIPE, domain_recipe_ops());
    memset(sim_sensor, 0, sizeof(sim_sensor));
    memset(sim_motor, 0, sizeof(sim_motor));
    fake_now = 10000;

    put_recipe(0, {"SET OUT 0 STATE 1", "WAIT 100", "WAIT SENSOR 2 1", "SET OUT 0 STATE 0", "WAIT MOTOR 0"}, 2);
    int32_t value = 0;
    reset_console_capture();
    machine_recipe_handle(recipe_event(EVT_START, 0));
    check(machine_get_state() == MS_RUNNING && recipe_runner_active() && logged("RECIPE 0 started"),
          "START RECIPE pasa a RUNNING");
    check(machine_get_param(DOMAIN_RECIPE, 0, PARAM_STATE, &value) && value == 1, "GET RECIPE 0 STATE = 1");

    recipe_loop();
    // un comando terminado pasa al paso siguiente en la misma vuelta
    check(out0_state() == 1 && recipe_runner_step() == 2, "paso 1: comando ejecutado");
    recipe_loop(3);
    check(recipe_runner_step() == 2, "paso 2: esperando 100 ms");
    fake_now += 99;
    recipe_loop(2);
    check(recipe_runner_step() == 2, "aún no han pasado 100 ms");
    fake_now += 1;
    recipe_loop(2);
    check(recipe_runner_step() == 3, "paso 3: esperando al sensor");
    check(machine_get_param(DOMAIN_RECIPE, 0, PARAM_STEP, &value) && value == 3, "GET RECIPE 0 STEP");
    sim_sensor[2] = 1;
    sim_motor[0] = 1; // motor en marcha
    recipe_loop(3);
    check(out0_state() == 0 && recipe_runner_step() == 5, "pasos 4 y 5: salida apagada, esperando al motor");

    reset_console_capture();
    machine_recipe_handle(recipe_event(EVT_SET, 0, PARAM_ADD, 0, "WAIT 1"));
    check(console_error_count() == 1 && fake_config.recipe[0].count == 5, "no se edita la receta en marcha");
    reset_console_capture();
    machine_recipe_handle(recipe_event(EVT_START, 1));
    check(console_error_count() == 1, "solo una receta a la vez");

    sim_motor[0] = 0;
    recipe_loop(2);
    check(recipe_runner_cycle() == 2 && recipe_runner_step() == 2 && out0_state() == 1,
          "segundo ciclo: vuelve a empezar por el paso 1");
    MenuView dash;
    dashboard_render(DASH_PRODUCTION, &dash);
    check(strcmp(dash.lines[0], "RUNNING  R0 2/5 c2/2") == 0, "dashboard: receta, paso/total y ciclo/total");
    fake_now += 100;
    reset_console_capture();
    recipe_loop(10);
    check(!recipe_runner_active() && machine_get_state() == MS_IDLE && out0_state() == 0 &&
              logged("RECIPE 0 done (2 cycles)"),
          "tras los ciclos vuelve a IDLE");

    // Un paso que falla aborta la receta con paro seguro
    put_recipe(2, {"SET OUT 0 STATE 1", "SET OUT 9 STATE 1", "WAIT 1"}, 1);
    reset_console_capture();
    machine_recipe_handle(recipe_event(EVT_START, 2));
    recipe_loop(4);
    check(!recipe_runner_active() && machine_get_state() == MS_IDLE && out0_state() == 0 &&
              logged("RECIPE 2 aborted at step 2"),
          "paso fallido: receta abortada y salidas a estado seguro");

    // STOP RECIPE y STOP global detienen la receta
    put_recipe(3, {"WAIT 100000"}, 0);
    machine_recipe_handle(recipe_event(EVT_START, 3));
    recipe_loop(2);
    reset_console_capture();
    machine_recipe_handle(recipe_event(EVT_STOP, 3));
    check(!recipe_runner_active() && machine_get_state() == MS_IDLE && logged("RECIPE 3 stopped at step 1"),
          "STOP RECIPE");
    machine_recipe_handle(recipe_event(EVT_START, 3));
    recipe_loop(2);
    push_and_run(EVT_STOP, DOMAIN_SYSTEM);
    check(!recipe_runner_active() && machine_get_state() == MS_IDLE, "STOP global");

    // FAULT y E-STOP la abortan
    machine_recipe_handle(recipe_event(EVT_START, 3));
    recipe_loop(2);
    machine_raise_fault(FAULT_HW);
    check(!recipe_runner_active() && machine_get_state() == MS_FAULT, "FAULT aborta la receta");
    reset_console_capture();
    machine_recipe_handle(recipe_event(EVT_START, 3));
    check(!recipe_runner_active() && console_error_count() == 1 && logged("needs IDLE"),
          "en FAULT no arranca");
    machine_init();

    // Receta vacía
    fake_config.recipe[1] = {};
    reset_console_capture();
    machine_recipe_handle(recipe_event(EVT_START, 1));
    check(machine_get_state() == MS_IDLE && console_error_count() == 1, "receta vacía: no arranca");

    // Forma de 6 tokens: SET RECIPE 0 STEP 3 "texto"
    char raw[6][COMMAND_TOKEN_BUFFER_SIZE] = {"SET", "RECIPE", "0", "STEP", "3", "WAIT 5"};
    const bool quoted[6] = {false, false, false, false, false, true};
    Token tokens[6] = {};
    Event evt = {};
    check(classify_tokens(raw, 6, tokens, quoted) == 0 && evaluate_command(tokens, 6, &evt) &&
              evt.domain == DOMAIN_RECIPE && evt.param == PARAM_STEP && evt.value == 3 &&
              strcmp(evt.val_string, "WAIT 5") == 0,
          "forma de 6 tokens: número y texto");
    output_all_off();
}

// --- WiFi ---------------------------------------------------------------------

static void test_net()
{
    fake_wifi_reset();
    net_init();
    fake_now = 50000;
    check(!net_start("", "x") && net_state() == NET_OFF, "sin SSID no conecta");
    check(net_start("Planta", "secreta123") && net_state() == NET_CONNECTING && fake_wifi_begins() == 1 &&
              fake_wifi_ssid() == "Planta" && fake_wifi_pass() == "secreta123",
          "net_start pide la conexión y vuelve enseguida");
    net_update();
    check(net_state() == NET_CONNECTING && fake_web_starts() == 0, "conectando: sin dashboard");

    reset_console_capture();
    fake_wifi_set_status(WIFI_DRV_CONNECTED);
    net_update();
    char ip[16];
    check(net_state() == NET_CONNECTED && fake_web_starts() == 1 && net_ip(ip, sizeof(ip)) &&
              strcmp(ip, "10.0.0.5") == 0 && logged("WIFI connected: dashboard http://10.0.0.5/"),
          "conectada: arranca el dashboard e informa de la dirección");
    net_update();
    check(fake_web_updates() == 1, "conectada: se atienden las peticiones web");

    fake_wifi_set_status(WIFI_DRV_CONNECTING); // pérdida de la red
    net_update();
    check(net_state() == NET_CONNECTING && fake_web_stops() == 1, "red perdida: dashboard parado, reconectando");
    fake_now += NET_CONNECT_TIMEOUT_MS;
    reset_console_capture();
    net_update();
    check(net_state() == NET_RETRY && fake_wifi_stops() == 1 && console_error_count() == 1 && logged("timeout"),
          "sin conexión en el tiempo máximo: espera para reintentar");
    fake_now += NET_RETRY_MS - 1;
    net_update();
    check(net_state() == NET_RETRY && fake_wifi_begins() == 1, "aún no reintenta");
    fake_now += 1;
    net_update();
    check(net_state() == NET_CONNECTING && fake_wifi_begins() == 2, "reintento tras NET_RETRY_MS");

    reset_console_capture();
    fake_wifi_set_status(WIFI_DRV_FAILED);
    net_update();
    check(net_state() == NET_RETRY && logged("network not found or wrong password"), "red no encontrada o clave mala");

    net_stop();
    check(net_state() == NET_OFF && fake_wifi_stops() == 3, "STOP apaga la WiFi");
}

static Event wifi_event(EventType type, ParamType param = PARAM_UNKNOW, const char *text = "")
{
    Event evt = {};
    evt.type = type;
    evt.domain = DOMAIN_WIFI;
    evt.param = param;
    snprintf(evt.val_string, sizeof(evt.val_string), "%s", text);
    return evt;
}

static void test_wifi_domain()
{
    fake_wifi_reset();
    fake_config.wifi = {};
    config_saves = 0;
    domain_wifi_init();
    check(net_state() == NET_OFF && fake_wifi_begins() == 0, "sin red guardada no conecta al arrancar");

    reset_console_capture();
    machine_wifi_handle(wifi_event(EVT_START));
    check(console_error_count() == 1 && net_state() == NET_OFF, "START sin SSID: error");

    reset_console_capture();
    machine_wifi_handle(wifi_event(EVT_SET, PARAM_SSID, ""));
    machine_wifi_handle(wifi_event(EVT_SET, PARAM_SSID, "123456789012345678901234567890123"));
    machine_wifi_handle(wifi_event(EVT_SET, PARAM_SSID, "Ca\xC3\xB1o"));
    machine_wifi_handle(wifi_event(EVT_SET, PARAM_PASS, "corta"));
    machine_wifi_handle(wifi_event(EVT_SET, PARAM_STATE, "1"));
    check(console_error_count() == 5 && fake_config.wifi.ssid[0] == '\0', "valores inválidos rechazados");

    machine_wifi_handle(wifi_event(EVT_SET, PARAM_SSID, "Planta"));
    machine_wifi_handle(wifi_event(EVT_SET, PARAM_PASS, "secreta123"));
    check(strcmp(fake_config.wifi.ssid, "Planta") == 0 && strcmp(fake_config.wifi.pass, "secreta123") == 0,
          "SSID y clave guardados en la configuración");

    machine_wifi_handle(wifi_event(EVT_START));
    check(net_state() == NET_CONNECTING && fake_wifi_ssid() == "Planta" && fake_config.wifi.autostart == 1,
          "START conecta y marca conectar al arrancar");
    reset_console_capture();
    machine_wifi_handle(wifi_event(EVT_GET));
    check(logged("WIFI STATE=CONNECTING SSID=\"Planta\" PASS=set AUTO=1 UNSAVED") && !logged("secreta123"),
          "GET informa sin mostrar la clave");
    machine_wifi_handle(wifi_event(EVT_SAVE));
    check(config_saves == 1, "SAVE guarda");

    fake_wifi_set_status(WIFI_DRV_CONNECTED);
    net_update();
    reset_console_capture();
    machine_wifi_handle(wifi_event(EVT_GET));
    check(logged("WIFI IP=10.0.0.5 RSSI=-61") && logged("WIFI dashboard http://10.0.0.5/"), "GET con conexión");
    int32_t value = -1;
    check(domain_wifi_ops()->get(0, PARAM_STATE, &value) && value == NET_CONNECTED, "GET WIFI 0 STATE");

    machine_wifi_handle(wifi_event(EVT_SET, PARAM_PASS, ""));
    check(fake_config.wifi.pass[0] == '\0', "clave vacía: red abierta");
    machine_wifi_handle(wifi_event(EVT_STOP));
    check(net_state() == NET_OFF && fake_config.wifi.autostart == 0, "STOP desconecta y desmarca el arranque");

    fake_wifi_reset();
    fake_config.wifi.autostart = 1;
    domain_wifi_init();
    check(net_state() == NET_CONNECTING && fake_wifi_begins() == 1, "con red guardada conecta al arrancar");
    net_stop();
}

static bool json_balanced(const char *s)
{
    int depth = 0;
    bool in_string = false;
    for (; *s; s++)
    {
        if (*s == '"')
            in_string = !in_string;
        else if (!in_string && (*s == '{' || *s == '['))
            depth++;
        else if (!in_string && (*s == '}' || *s == ']'))
            depth--;
        if (depth < 0)
            return false;
    }
    return depth == 0 && !in_string;
}

static void test_status_report()
{
    eventQueue_init();
    machine_init();
    output_init();
    machine_register_domain(DOMAIN_OUTPUT, domain_output_ops());
    machine_register_domain(DOMAIN_RECIPE, domain_recipe_ops());
    static char json[STATUS_REPORT_MAX];
    const size_t len = status_report_json(json, sizeof(json));
    const std::string s(json);
    check(len > 0 && len == s.size() && json_balanced(json), "JSON completo y bien anidado");
    check(s.find("\"state\":\"IDLE\"") != std::string::npos && s.find("\"fault\":\"NONE\"") != std::string::npos &&
              s.find("\"recipe\":null") != std::string::npos,
          "estado general");
    check(s.find("{\"id\":0,\"name\":\"MOTOR1\"") != std::string::npos &&
              s.find("{\"id\":1,\"name\":\"SENS2\"") != std::string::npos &&
              s.find("{\"id\":0,\"name\":\"RELAY1\",\"pwm\":false") != std::string::npos &&
              s.find("{\"id\":1,\"name\":\"PWM1\",\"pwm\":true") != std::string::npos,
          "motores, sensores y salidas con sus nombres de config/");

    machine_register_domain(DOMAIN_COUNTER, domain_counter_ops());
    sensor_init();
    counter_init();
    check(counter_assign(1, 1), "contador 1 asignado a SENS2");
    status_report_json(json, sizeof(json));
    const std::string with_counters(json);
    check(with_counters.find("\"counters\":[{\"id\":0,\"input\":-1,\"input_name\":\"\"") != std::string::npos &&
              with_counters.find("{\"id\":1,\"input\":1,\"input_name\":\"SENS2\",\"value\":0,\"running\":true}") !=
                  std::string::npos,
          "contadores en el JSON");

    char small[64];
    check(status_report_json(small, sizeof(small)) == 0 && small[0] == '\0', "buffer pequeño: 0 y cadena vacía");
}

// --- Contadores ----------------------------------------------------------------

// Una activación completa de SENS2 (activo en bajo, antirrebote de 10 ms).
static void pulse_sens2()
{
    const uint8_t pin = SENSOR_TABLE[1].pin;
    input_level[pin] = LOW;
    for (int i = 0; i < 3; i++)
    {
        fake_now += 10;
        sensor_update();
        counter_update();
    }
    input_level[pin] = HIGH;
    for (int i = 0; i < 3; i++)
    {
        fake_now += 10;
        sensor_update();
        counter_update();
    }
}

static void test_counter_module()
{
    fake_now = 20000;
    for (const SensorDef &def : SENSOR_TABLE)
        input_level[def.pin] = HIGH;
    sensor_init();
    counter_init();
    check(counter_input(0) == COUNTER_NO_INPUT && counter_value(0) == 0 && counter_running(0),
          "arranca sin entrada, a 0 y en marcha");
    pulse_sens2();
    check(counter_value(0) == 0, "sin entrada no cuenta");

    check(counter_assign(0, 1) && counter_input(0) == 1, "asignar SENS2");
    pulse_sens2();
    pulse_sens2();
    pulse_sens2();
    check(counter_value(0) == 3, "cuenta las activaciones reales de la entrada");

    counter_set_running(0, false);
    pulse_sens2();
    check(counter_value(0) == 3, "en pausa no cuenta");
    counter_set_running(0, true);
    pulse_sens2();
    check(counter_value(0) == 4, "al reanudar, solo las nuevas");

    check(counter_set_value(0, 0) && counter_value(0) == 0, "borrar");
    check(!counter_set_value(0, -1) && !counter_set_value(0, SENSOR_LIMIT + 1), "valor fuera de rango");

    sensor_set_count(1, 0); // alguien pone a cero el recuento del sensor
    counter_update();
    pulse_sens2();
    check(counter_value(0) == 1, "si el sensor se pone a cero, el contador no salta");

    check(counter_assign(1, 1), "dos contadores sobre la misma entrada");
    pulse_sens2();
    check(counter_value(0) == 2 && counter_value(1) == 1, "cada uno cuenta desde su asignación");
    check(counter_assign(0, 2) && counter_value(0) == 0, "reasignar pone la cuenta a 0");
    check(!counter_assign(0, 9) && counter_input(0) == 2, "entrada inexistente rechazada");
    check(counter_assign(0, COUNTER_NO_INPUT) && counter_input(0) == COUNTER_NO_INPUT, "quitar la entrada");
    check(!counter_valid(COUNTER_COUNT), "contador inexistente");
}

static void test_counter_rate()
{
    fake_now = 100000;
    for (const SensorDef &def : SENSOR_TABLE)
        input_level[def.pin] = HIGH;
    sensor_init();
    counter_init();
    check(counter_assign(0, 1) && counter_rate(0) == 0, "recién asignado: ritmo 0");
    check(counter_rate(1) == 0 && counter_rate(COUNTER_COUNT) == 0, "sin entrada o inexistente: 0");

    // Una activación por segundo durante dos minutos: 60 por minuto.
    for (int s = 0; s < 120; s++)
    {
        pulse_sens2(); // 60 ms
        fake_now += 940;
        sensor_update();
        counter_update();
    }
    const int32_t rate = counter_rate(0);
    check(rate >= 58 && rate <= 62, "1 por segundo: ~60 u/min");

    check(counter_set_value(0, 0) && counter_rate(0) == 0, "al borrar, el ritmo vuelve a 0");
    for (int s = 0; s < 10; s++)
    {
        pulse_sens2();
        pulse_sens2();
        fake_now += 880;
        sensor_update();
        counter_update();
    }
    const int32_t fast = counter_rate(0);
    check(fast >= 115 && fast <= 125, "tras borrar mide enseguida: 2 por segundo, ~120 u/min");

    counter_set_running(0, false);
    for (int s = 0; s < 70; s++)
    {
        fake_now += 1000;
        sensor_update();
        counter_update();
    }
    check(counter_rate(0) == 0, "en pausa baja hasta 0");
}

static void check_widths(const MenuView &view, const char *what)
{
    bool ok = view.count == MENU_MAX_VISIBLE;
    for (const auto &line : view.lines)
        ok = ok && strlen(line) <= DASH_WIDTH;
    check(ok, what);
}

static void test_dashboard()
{
    eventQueue_init();
    machine_init();
    fake_now = (3UL * 3600UL + 12UL * 60UL) * 1000UL; // 3 h 12 min encendido
    for (const SensorDef &def : SENSOR_TABLE)
        input_level[def.pin] = HIGH;
    sensor_init();
    output_init();
    motor_init();
    counter_init();
    fake_wifi_reset();
    net_init();
    telnet_set_password("");

    MenuView view;
    dashboard_render(DASH_PRODUCTION, &view);
    check_widths(view, "producción: 4 líneas de 20 como máximo");
    check(strcmp(view.lines[0], "IDLE") == 0, "producción: estado sin receta");
    check(strcmp(view.lines[1], "Contador sin asignar") == 0 && view.lines[2][0] == '\0',
          "producción: sin contador asignado");
    check(strcmp(view.lines[3], "M0 - M1 -") == 0, "producción: motores parados, sin WiFi ni telnet");

    check(counter_assign(1, 1) && counter_set_value(1, 123456), "contador 1 sobre SENS2");
    dashboard_render(DASH_PRODUCTION, &view);
    check(strcmp(view.lines[1], "C1 SENS2     123.456") == 0, "producción: contador principal con miles");
    check(strcmp(view.lines[2], "Ritmo        0 u/min") == 0, "producción: ritmo");
    counter_set_running(1, false);
    dashboard_render(DASH_PRODUCTION, &view);
    check(strncmp(view.lines[2], "Pausa", 5) == 0, "producción: contador en pausa");
    counter_set_running(1, true);

    machine_raise_fault(FAULT_HW);
    dashboard_render(DASH_PRODUCTION, &view);
    check(strcmp(view.lines[0], "FAULT") == 0 && strcmp(view.lines[1], "Fallo: HW") == 0 &&
              strcmp(view.lines[2], "Corregir + RESET") == 0,
          "producción: FAULT con motivo y qué hacer");
    machine_init();

    dashboard_render(DASH_IO, &view);
    check_widths(view, "E/S: 4 líneas de 20 como máximo");
    check(strcmp(view.lines[0], "IN 0 0 0 0 0 0") == 0, "E/S: estado de las 6 entradas");
    check(strcmp(view.lines[1], "OUT 0 0") == 0, "E/S: salidas apagadas");
    check(strncmp(view.lines[2], "S2 ", 3) == 0 && strstr(view.lines[2], "% S3 ") && strstr(view.lines[2], "mV"),
          "E/S: analógicas con su unidad");
    check(strcmp(view.lines[3], "P0 0 P1 0") == 0, "E/S: posición de los motores");
    output_set_duty(1, 45);
    output_start(1);
    output_set_state(0, 1);
    dashboard_render(DASH_IO, &view);
    check(strcmp(view.lines[1], "OUT 1 45%") == 0, "E/S: relé activo y PWM con su nivel");
    output_set_state(0, 0);
    output_stop(1);

    dashboard_render(DASH_SYSTEM, &view);
    check_widths(view, "sistema: 4 líneas de 20 como máximo");
    check(strcmp(view.lines[0], "WiFi apagada") == 0 && view.lines[1][0] == '\0', "sistema: sin red");
    check(strcmp(view.lines[2], "Activo 3h12m") == 0, "sistema: tiempo encendido (sin hora: reloj sin ajustar)");
    check(strcmp(view.lines[3], "Reinicio ENCENDIDO") == 0, "sistema: motivo del último reinicio");

    net_start("Planta", "secreta123");
    fake_wifi_set_status(WIFI_DRV_CONNECTED);
    net_update();
    dashboard_render(DASH_SYSTEM, &view);
    check(strncmp(view.lines[0], "IP ", 3) == 0 && strcmp(view.lines[1], "Senal -61dBm Tel:off") == 0,
          "sistema: IP, señal y telnet desactivado");
    telnet_set_password("secreta123");
    dashboard_render(DASH_SYSTEM, &view);
    check(strcmp(view.lines[1], "Senal -61dBm  Tel:no") == 0, "sistema: telnet sin sesión");
    dashboard_render(DASH_PRODUCTION, &view);
    check(strcmp(view.lines[3], "M0 - M1 -         W") == 0, "producción: indicador W con WiFi");
    net_stop();
    telnet_set_password("");

    fake_now = 59UL * 1000UL;
    dashboard_render(DASH_SYSTEM, &view);
    check(strcmp(view.lines[2], "Activo 0m59s") == 0, "sistema: menos de una hora");
    fake_now = (2UL * 86400UL + 5UL * 3600UL) * 1000UL;
    dashboard_render(DASH_SYSTEM, &view);
    check(strcmp(view.lines[2], "Activo 2d05h") == 0, "sistema: más de un día");

    check(dashboard_next_page(DASH_PRODUCTION, 1) == DASH_IO && dashboard_next_page(DASH_SYSTEM, 1) == DASH_PRODUCTION &&
              dashboard_next_page(DASH_PRODUCTION, -1) == DASH_SYSTEM,
          "páginas: siguiente y anterior con vuelta");
}

static Event counter_event(EventType type, uint8_t id, ParamType param = PARAM_UNKNOW, int32_t value = 0)
{
    Event evt = {};
    evt.type = type;
    evt.domain = DOMAIN_COUNTER;
    evt.id = id;
    evt.param = param;
    evt.value = value;
    return evt;
}

static void test_counter_domain()
{
    fake_now = 30000;
    for (const SensorDef &def : SENSOR_TABLE)
        input_level[def.pin] = HIGH;
    sensor_init();
    for (uint8_t i = 0; i < CONFIG_COUNTER_COUNT; i++)
        fake_config.counter.input[i] = -1;
    fake_config.counter.input[2] = 1;
    config_saves = 0;
    domain_counter_init();
    check(counter_input(2) == 1 && counter_input(0) == COUNTER_NO_INPUT, "init aplica las entradas guardadas");

    machine_counter_handle(counter_event(EVT_SET, 0, PARAM_INPUT, 1));
    check(counter_input(0) == 1 && fake_config.counter.input[0] == 1, "SET COUNTER 0 INPUT 1");
    pulse_sens2();
    pulse_sens2();
    reset_console_capture();
    machine_counter_handle(counter_event(EVT_GET, 0));
    check(logged("COUNTER 0 INPUT=1 (SENS2) VALUE=2 RUNNING"), "GET COUNTER 0");

    const DomainOps *ops = domain_counter_ops();
    int32_t value = -1;
    check(ops->get(0, PARAM_VALUE, &value) && value == 2 && ops->get(0, PARAM_INPUT, &value) && value == 1 &&
              ops->get(0, PARAM_STATE, &value) && value == 1 && !ops->safe_stop,
          "lecturas para el núcleo, el menú y el dashboard");

    machine_counter_handle(counter_event(EVT_STOP, 0));
    pulse_sens2();
    check(counter_value(0) == 2 && ops->get(0, PARAM_STATE, &value) && value == 0, "STOP pausa");
    machine_counter_handle(counter_event(EVT_START, 0));
    machine_counter_handle(counter_event(EVT_SET, 0, PARAM_VALUE, 0));
    check(counter_value(0) == 0 && counter_running(0), "START reanuda y VALUE 0 borra");

    reset_console_capture();
    machine_counter_handle(counter_event(EVT_SET, 0, PARAM_INPUT, 7));
    machine_counter_handle(counter_event(EVT_SET, 0, PARAM_STATE, 1));
    check(console_error_count() == 2 && counter_input(0) == 1, "entrada inexistente y STATE rechazados");

    machine_counter_handle(counter_event(EVT_SAVE, 0));
    check(config_saves == 1, "SAVE guarda las entradas");

    fake_config.counter.input[3] = 9;
    reset_console_capture();
    domain_counter_init();
    check(console_error_count() == 1 && fake_config.counter.input[3] == -1 && counter_value(0) == 0,
          "entrada guardada inexistente: ninguna; la cuenta empieza en 0");
}

// --- Consola por red (sesión) ----------------------------------------------------

static std::string sess_out;
static unsigned sess_closes = 0;
static TransportMirror current_mirror = nullptr;
static void sess_send(const char *text) { sess_out += text; }
static void sess_close() { ++sess_closes; }
static const SessionIO SESS_IO = {sess_send, sess_close};
void Transport_SetMirror(TransportMirror mirror) { current_mirror = mirror; }

static void type(const char *text, uint32_t now)
{
    for (; *text; text++)
        session_feed(static_cast<uint8_t>(*text), now);
}

static bool pop_net_event(EventType type_expected)
{
    Event evt = {};
    return eventQueue_pop(&evt) && evt.type == type_expected && evt.source == EVT_SRC_NET;
}

static void test_console_session()
{
    eventQueue_init();
    reset_console_capture();
    sess_out.clear();
    sess_closes = 0;
    session_open(&SESS_IO, "secreto123", 1000);
    check(sess_out.compare(0, 6, "\xFF\xFB\x01\xFF\xFB\x03") == 0 && sess_out.find("Password: ") != std::string::npos,
          "negociación telnet (eco del servidor) y petición de contraseña");

    sess_out.clear();
    type("abcdefgh\r\n", 1100);
    check(!session_authenticated() && sess_out.find("abcdefgh") == std::string::npos &&
              sess_out.find("Wrong password") != std::string::npos && current_mirror == nullptr &&
              console_error_count() == 1,
          "contraseña incorrecta: no se muestra, se avisa y se registra");
    type("secreto123\r\n", 1200);
    check(session_authenticated() && current_mirror == sess_send && sess_out.find("Welcome") != std::string::npos,
          "contraseña correcta: sesión abierta y salida de la consola copiada");

    sess_out.clear();
    type("GET\r\n", 1300);
    check(sess_out.find("GET") != std::string::npos && pop_net_event(EVT_GET) && eventQueue_isEmpty(),
          "comando con eco; un solo evento con origen red (CR LF)");
    type("GEX\x7fT\r", 1400);
    check(sess_out.find("\b \b") != std::string::npos && pop_net_event(EVT_GET), "borrado");
    const char iac[] = {'\xFF', '\xFD', '\x01', '\xFF', '\xFE', '\x03', '\0'};
    type(iac, 1500);
    type("\x1b[AGET\r\n", 1500);
    check(pop_net_event(EVT_GET) && eventQueue_isEmpty(), "negociación telnet y teclas ANSI descartadas");
    type("STOP\n", 1600);
    check(pop_net_event(EVT_STOP), "LF suelto también cierra la línea");

    reset_console_capture();
    for (int i = 0; i < COMMAND_MAX_LINE_LENGTH + 5; i++)
        session_feed('x', 1700);
    type("\r\n", 1700);
    check(eventQueue_isEmpty() && console_error_count() == 1, "línea demasiado larga rechazada");

    session_tick(1700 + SESSION_IDLE_TIMEOUT_MS - 1);
    check(session_active(), "aún no caduca");
    session_tick(1700 + SESSION_IDLE_TIMEOUT_MS);
    check(!session_active() && sess_closes == 1 && current_mirror == nullptr &&
              sess_out.find("Session closed (idle)") != std::string::npos,
          "sesión cerrada por inactividad");

    // Tres intentos fallidos
    reset_console_capture();
    sess_out.clear();
    session_open(&SESS_IO, "secreto123", 5000);
    type("uno\rdos\rtres\r", 5100);
    check(!session_active() && sess_closes == 2 && console_error_count() == 3 &&
              sess_out.find("Too many attempts") != std::string::npos,
          "tres intentos fallidos: conexión cerrada");

    // Sin escribir la contraseña a tiempo
    session_open(&SESS_IO, "secreto123", 9000);
    session_tick(9000 + SESSION_LOGIN_TIMEOUT_MS);
    check(!session_active() && sess_closes == 3, "tiempo máximo para la contraseña");

    // El cliente se desconecta
    session_open(&SESS_IO, "secreto123", 20000);
    type("secreto123\r", 20100);
    session_end();
    check(!session_active() && current_mirror == nullptr && sess_closes == 3, "desconexión del cliente");
}

static void test_custom_length()
{
    Event evt = {};
    evt.type = EVT_SAVE;
    evt.domain = DOMAIN_CUSTOM;
    evt.id = 0;
    strcpy(evt.val_string, "12345678901234567");
    config_saves = 0;
    reset_console_capture();
    machine_custom_handle(evt);
    check(console_error_count() == 1 && config_saves == 0, "CUSTOM rechaza más de 16 caracteres");
    strcpy(evt.val_string, "1234567890123456");
    machine_custom_handle(evt);
    check(config_saves == 1 && strcmp(fake_config.customer[0], "1234567890123456") == 0,
          "CUSTOM acepta 16 caracteres");
}

int main(int argc, char **argv)
{
    const char *group = argc > 1 ? argv[1] : "all";
    if (strcmp(group, "all") == 0 || strcmp(group, "numbers") == 0)
        test_numbers();
    if (strcmp(group, "all") == 0 || strcmp(group, "ids") == 0)
        test_ids();
    if (strcmp(group, "all") == 0 || strcmp(group, "ids") == 0)
    {
        test_keywords();
        test_single_word_commands();
        test_help();
    }
    if (strcmp(group, "all") == 0 || strcmp(group, "fsm") == 0)
        test_fsm();
    if (strcmp(group, "all") == 0 || strcmp(group, "recipe") == 0)
    {
        test_recipe_parse();
        test_recipe_edit();
        test_recipe_run();
    }
    if (strcmp(group, "all") == 0 || strcmp(group, "wifi") == 0)
    {
        test_console_session();
        test_net();
        test_wifi_domain();
        test_status_report();
    }
    if (strcmp(group, "all") == 0 || strcmp(group, "counter") == 0)
    {
        test_counter_module();
        test_counter_rate();
        test_counter_domain();
    }
    if (strcmp(group, "all") == 0 || strcmp(group, "led") == 0)
    {
        test_led_running_reapply();
        test_status_led();
    }
    if (strcmp(group, "all") == 0 || strcmp(group, "clock") == 0)
        test_datetime();
    if (strcmp(group, "all") == 0 || strcmp(group, "output") == 0)
    {
        test_outputs();
        test_output_domain();
    }
    if (strcmp(group, "all") == 0 || strcmp(group, "sensor") == 0)
    {
        test_sensors();
        test_sensor_domain();
    }
    if (strcmp(group, "all") == 0 || strcmp(group, "motor") == 0)
    {
        test_motors();
        test_motor_domain();
    }
    if (strcmp(group, "all") == 0 || strcmp(group, "input") == 0)
    {
        test_parser_input();
        test_serial_input();
    }
    if (strcmp(group, "all") == 0 || strcmp(group, "ui") == 0)
    {
        test_display_select();
        test_menu_format();
        test_dashboard();
        test_splash_module();
        test_splash_language();
        test_splash_domain();
        test_custom_length();
    }
    if (strcmp(group, "all") == 0 || strcmp(group, "fsm") == 0)
    {
        test_factory();
        test_command_results();
    }
    printf("%u comprobaciones, %u fallos (%s)\n", checks, failures, group);
    return failures || checks == 0 ? 1 : 0;
}

#include "dashboard.h"

#include <Arduino.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config/machine_config.h"
#include "config/motors.h"
#include "config/sensors.h"
#include "core/fsm/machine.h"
#include "input/recipe/recipe_runner.h"
#include "modules/counter/counter.h"
#include "modules/motor/motor.h"
#include "modules/net/console_session.h"
#include "modules/net/net.h"
#include "modules/net/telnet_console.h"
#include "modules/output/output.h"
#include "modules/persistence/persistence.h"
#include "modules/sensor/sensor.h"
#include "modules/system/system.h"

static_assert(DASH_WIDTH < MENU_LINE_LEN, "una línea del dashboard debe caber en MenuView");

namespace
{
// Texto que se va añadiendo a una línea sin pasar de DASH_WIDTH.
struct Line
{
    char text[DASH_WIDTH + 1];
    size_t len;

    Line() : len(0) { text[0] = '\0'; }

    // Añade el texto entero o nada; false si no cabe.
    bool add(const char *format, ...)
    {
        char piece[MENU_LINE_LEN];
        va_list args;
        va_start(args, format);
        vsnprintf(piece, sizeof(piece), format, args);
        va_end(args);
        const size_t n = strlen(piece);
        if (len + n > DASH_WIDTH)
            return false;
        memcpy(text + len, piece, n + 1);
        len += n;
        return true;
    }
};

// `left` a la izquierda y `right` pegado al margen derecho; si no caben los
// dos, `right` se recorta. Sin espacios al final (el driver rellena la línea).
void left_right(char *out, const char *left, const char *right)
{
    const int room = DASH_WIDTH - static_cast<int>(strlen(right));
    const int left_len = static_cast<int>(strlen(left));
    const int width = room > left_len ? room : left_len + 1;
    snprintf(out, DASH_WIDTH + 1, "%-*s%s", width, left, right);
    for (size_t n = strlen(out); n > 0 && out[n - 1] == ' '; n--)
        out[n - 1] = '\0';
}

// 1234567 -> "1.234.567"
void format_thousands(int32_t value, char *out, size_t size)
{
    char digits[12];
    snprintf(digits, sizeof(digits), "%ld", static_cast<long>(labs(static_cast<long>(value))));
    const size_t n = strlen(digits);
    size_t pos = 0;
    if (value < 0 && pos + 1 < size)
        out[pos++] = '-';
    for (size_t i = 0; i < n && pos + 1 < size; i++)
    {
        if (i > 0 && (n - i) % 3 == 0 && pos + 1 < size)
            out[pos++] = '.';
        if (pos + 1 < size)
            out[pos++] = digits[i];
    }
    out[pos] = '\0';
}

// Tiempo encendido en 6 caracteres como máximo: "12m30s", "23h59m", "49d23h".
void format_uptime(uint32_t seconds, char *out, size_t size)
{
    if (seconds < 3600UL)
        snprintf(out, size, "%lum%02lus", static_cast<unsigned long>(seconds / 60), static_cast<unsigned long>(seconds % 60));
    else if (seconds < 86400UL)
        snprintf(out, size, "%luh%02lum", static_cast<unsigned long>(seconds / 3600),
                 static_cast<unsigned long>((seconds / 60) % 60));
    else
        snprintf(out, size, "%lud%02luh", static_cast<unsigned long>(seconds / 86400),
                 static_cast<unsigned long>((seconds / 3600) % 24));
}

// "R0 5/12 c2/10": receta, paso/total y ciclo; lo más largo que quepa en `room`.
void recipe_text(char *out, size_t size, size_t room)
{
    out[0] = '\0';
    if (!recipe_runner_active())
        return;
    const uint8_t id = recipe_runner_recipe();
    if (id >= CONFIG_RECIPE_COUNT)
        return;
    const RecipeConfig &r = machine_config_get()->recipe[id];
    const unsigned step = recipe_runner_step();
    const unsigned cycle = recipe_runner_cycle();
    char options[3][40]; // holgado: luego se elige la que cabe
    snprintf(options[0], sizeof(options[0]), "R%u %u/%u c%u/%u", static_cast<unsigned>(id), step,
             static_cast<unsigned>(r.count), cycle, static_cast<unsigned>(r.cycles));
    snprintf(options[1], sizeof(options[1]), "R%u %u/%u c%u", static_cast<unsigned>(id), step,
             static_cast<unsigned>(r.count), cycle);
    snprintf(options[2], sizeof(options[2]), "R%u %u/%u", static_cast<unsigned>(id), step,
             static_cast<unsigned>(r.count));
    // Una sola pasada: sin ciclos (1) no se muestran; sin fin (0), sin total.
    const int first = r.cycles == 1 ? 2 : (r.cycles == 0 ? 1 : 0);
    for (int i = first; i < 3; i++)
    {
        if (strlen(options[i]) <= room)
        {
            snprintf(out, size, "%s", options[i]);
            return;
        }
    }
}

// Primer contador con entrada asignada, o -1.
int main_counter(void)
{
    for (uint8_t id = 0; id < COUNTER_COUNT; id++)
        if (counter_input(id) != COUNTER_NO_INPUT)
            return id;
    return -1;
}

// Motores (velocidad real o '-' en reposo) e indicadores de red.
void motors_line(char *out)
{
    Line line;
    for (uint8_t i = 0; i < MOTOR_COUNT; i++)
    {
        const char *sep = i ? " " : "";
        if (motor_get_state(i) == MotorState::IDLE)
            line.add("%sM%u -", sep, static_cast<unsigned>(i));
        else
            line.add("%sM%u %ld%s", sep, static_cast<unsigned>(i),
                     static_cast<long>(labs(static_cast<long>(motor_get_current_speed(i)))),
                     MOTOR_COUNT == 1 ? "p/s" : "");
    }
    const char indicators[3] = {net_state() == NET_CONNECTED ? 'W' : ' ', session_authenticated() ? 'T' : ' ', '\0'};
    left_right(out, line.text, indicators);
}

void page_production(MenuView *view)
{
    const MachineState st = machine_get_state();
    const char *state_name = machine_state_name(st);

    char recipe[MENU_LINE_LEN];
    recipe_text(recipe, sizeof(recipe), DASH_WIDTH - strlen(state_name) - 1);
    left_right(view->lines[0], state_name, recipe);

    if (st == MS_FAULT)
    {
        snprintf(view->lines[1], DASH_WIDTH + 1, "Fallo: %s", machine_fault_name(machine_get_fault()));
        snprintf(view->lines[2], DASH_WIDTH + 1, "Corregir + RESET");
    }
    else if (st == MS_ESTOP)
    {
        snprintf(view->lines[1], DASH_WIDTH + 1, "Parada emergencia");
        snprintf(view->lines[2], DASH_WIDTH + 1, "Liberar + RESET");
    }
    else
    {
        const int id = main_counter();
        if (id < 0)
        {
            snprintf(view->lines[1], DASH_WIDTH + 1, "Contador sin asignar");
        }
        else
        {
            const uint8_t c = static_cast<uint8_t>(id);
            char left[MENU_LINE_LEN], value[16];
            snprintf(left, sizeof(left), "C%u %s", static_cast<unsigned>(c), SENSOR_TABLE[counter_input(c)].name);
            format_thousands(counter_value(c), value, sizeof(value));
            left_right(view->lines[1], left, value);

            char rate[16];
            snprintf(rate, sizeof(rate), "%ld u/min", static_cast<long>(counter_rate(c)));
            left_right(view->lines[2], counter_running(c) ? "Ritmo" : "Pausa", rate);
        }
    }
    motors_line(view->lines[3]);
}

void page_io(MenuView *view)
{
    // Estados de todas las entradas (las analógicas: su umbral), en el orden
    // de config/sensors.h; con muchas entradas, sin espacios.
    const bool spaced = 2 + 2 * SENSOR_COUNT <= DASH_WIDTH;
    Line in;
    in.add(spaced ? "IN" : "IN ");
    for (uint8_t i = 0; i < SENSOR_COUNT; i++)
        in.add(spaced ? " %ld" : "%ld", static_cast<long>(sensor_get_state(i)));
    memcpy(view->lines[0], in.text, in.len + 1);

    // Salidas: 0/1, las PWM con su nivel cuando están activas.
    Line out;
    out.add("OUT");
    for (uint8_t i = 0; i < ACTUATOR_COUNT; i++)
    {
        const long state = static_cast<long>(output_get_state(i));
        if (output_is_pwm(i) && state)
            out.add(" %ld%%", static_cast<long>(output_get_duty(i)));
        else
            out.add(" %ld", state);
    }
    memcpy(view->lines[1], out.text, out.len + 1);

    // Valores analógicos con su unidad, los que quepan.
    Line analog;
    for (uint8_t i = 0; i < SENSOR_COUNT; i++)
    {
        if (!sensor_is_analog(i))
            continue;
        if (!analog.add("%sS%u %ld%s", analog.len ? " " : "", static_cast<unsigned>(i),
                        static_cast<long>(sensor_get_value(i)), SENSOR_TABLE[i].unit))
            break;
    }
    memcpy(view->lines[2], analog.text, analog.len + 1);

    // Posición de los motores (pasos).
    Line pos;
    for (uint8_t i = 0; i < MOTOR_COUNT; i++)
        pos.add("%sP%u %ld", i ? " " : "", static_cast<unsigned>(i), static_cast<long>(motor_get_position(i)));
    memcpy(view->lines[3], pos.text, pos.len + 1);
}

void page_system(MenuView *view)
{
    char ip[16];
    const NetState net = net_state();
    if (net == NET_CONNECTED && net_ip(ip, sizeof(ip)))
        snprintf(view->lines[0], DASH_WIDTH + 1, "IP %s", ip);
    else if (net == NET_CONNECTING)
        snprintf(view->lines[0], DASH_WIDTH + 1, "WiFi conectando");
    else if (net == NET_RETRY)
        snprintf(view->lines[0], DASH_WIDTH + 1, "WiFi reintentando");
    else
        snprintf(view->lines[0], DASH_WIDTH + 1, "WiFi apagada");

    if (net == NET_CONNECTED)
    {
        char signal[MENU_LINE_LEN];
        snprintf(signal, sizeof(signal), "Senal %lddBm", static_cast<long>(net_rssi()));
        const char *telnet = !telnet_enabled() ? "Tel:off" : (session_authenticated() ? "Tel:si" : "Tel:no");
        left_right(view->lines[1], signal, telnet);
    }

    char uptime[12], left[MENU_LINE_LEN], clock[8] = "";
    format_uptime(static_cast<uint32_t>(millis() / 1000UL), uptime, sizeof(uptime));
    snprintf(left, sizeof(left), "Activo %s", uptime);
    int32_t hour = 0, minute = 0;
    if (machine_get_param(DOMAIN_CLOCK, 0, PARAM_HOUR, &hour) && machine_get_param(DOMAIN_CLOCK, 0, PARAM_MINUTE, &minute))
        snprintf(clock, sizeof(clock), "%02ld:%02ld", static_cast<long>(hour), static_cast<long>(minute));
    left_right(view->lines[2], left, clock);

    snprintf(view->lines[3], DASH_WIDTH + 1, "Reinicio %s", system_reset_reason_short());
}
} // namespace

void dashboard_render(DashboardPage page, MenuView *view)
{
    memset(view, 0, sizeof(*view));
    view->count = MENU_MAX_VISIBLE;
    switch (page)
    {
    case DASH_IO:
        page_io(view);
        break;
    case DASH_SYSTEM:
        page_system(view);
        break;
    default:
        page_production(view);
        break;
    }
}

DashboardPage dashboard_next_page(DashboardPage page, int8_t direction)
{
    const int n = DASH_PAGE_COUNT;
    const int next = (static_cast<int>(page) + (direction < 0 ? n - 1 : 1)) % n;
    return static_cast<DashboardPage>(next);
}

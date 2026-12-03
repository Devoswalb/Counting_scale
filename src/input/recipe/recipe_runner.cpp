#include "recipe_runner.h"

#include <Arduino.h>
#include <string.h>

#include "config/machine_config.h"
#include "core/fsm/machine.h"
#include "core/model/domain_capabilities.h"
#include "input/command/parser.h"
#include "lib/utils/utils.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"

typedef enum
{
    PHASE_IDLE = 0,
    PHASE_NEXT,        // lanzar el paso actual
    PHASE_WAIT_RESULT, // comando encolado: esperar a que la FSM lo ejecute
    PHASE_WAITING      // paso WAIT en curso
} Phase;

static Phase phase = PHASE_IDLE;
static uint8_t recipe = 0;
static uint8_t step = 0;       // índice (0..count-1)
static uint16_t completed = 0; // ciclos terminados
static RecipeStep wait_step;
static uint32_t wait_since = 0;

//------------------------------------------------------------
// Análisis de un paso
//------------------------------------------------------------

static bool id_in_range(DomainType domain, int32_t id)
{
    const DomainCapabilities *caps = get_domain_capabilities(domain);
    return caps && id >= caps->id_range.min && id <= caps->id_range.max;
}

static RecipeStepKind wait_usage(void)
{
    Console_Print(MSG_ERR, "Usage: WAIT <ms> | WAIT SENSOR <id> <0|1> | WAIT MOTOR <id>");
    return STEP_INVALID;
}

static RecipeStepKind parse_wait(char *words[], int count, RecipeStep *out)
{
    int32_t a = 0, b = 0;
    if (count == 2 && utils_parse_int32(words[1], &a) && a >= 0 && a <= RECIPE_MAX_WAIT_MS)
    {
        out->kind = STEP_WAIT_TIME;
        out->value = a;
        return out->kind;
    }
    if (count == 4 && strcmp(words[1], "SENSOR") == 0 && utils_parse_int32(words[2], &a) &&
        utils_parse_int32(words[3], &b) && id_in_range(DOMAIN_SENSOR, a) && (b == 0 || b == 1))
    {
        out->kind = STEP_WAIT_SENSOR;
        out->id = static_cast<uint8_t>(a);
        out->value = b;
        return out->kind;
    }
    if (count == 3 && strcmp(words[1], "MOTOR") == 0 && utils_parse_int32(words[2], &a) &&
        id_in_range(DOMAIN_MOTOR, a))
    {
        out->kind = STEP_WAIT_MOTOR;
        out->id = static_cast<uint8_t>(a);
        return out->kind;
    }
    return wait_usage();
}

RecipeStepKind recipe_parse_step(const char *text, RecipeStep *out)
{
    RecipeStep dummy;
    if (!out)
        out = &dummy;
    *out = {};
    if (!text)
        return STEP_INVALID;

    // Palabras en mayúsculas para reconocer WAIT (los comandos los analiza el parser).
    char copy[CONFIG_RECIPE_STEP_LEN];
    utils_strcopy_safe(copy, text, sizeof(copy));
    utils_to_uppercase(copy);
    char *words[5];
    int count = 0;
    for (char *w = strtok(copy, " \t"); w && count < 5; w = strtok(nullptr, " \t"))
        words[count++] = w;
    if (count == 0)
    {
        Console_Print(MSG_ERR, "RECIPE: empty step");
        return STEP_INVALID;
    }
    if (strcmp(words[0], "WAIT") == 0)
        return count <= 4 ? parse_wait(words, count, out) : wait_usage();

    Event evt;
    if (!parser_build_event(text, &evt))
        return STEP_INVALID; // el parser ya explicó el motivo
    if (evt.domain == DOMAIN_SYSTEM || evt.domain == DOMAIN_RECIPE || evt.domain == DOMAIN_MENU ||
        evt.type == EVT_HELP || evt.type == EVT_FACTORY)
    {
        Console_Print(MSG_ERR, "RECIPE: command not allowed in a recipe");
        return STEP_INVALID;
    }
    out->kind = STEP_COMMAND;
    return out->kind;
}

//------------------------------------------------------------
// Ejecución
//------------------------------------------------------------

static const RecipeConfig &current(void)
{
    return machine_config_get()->recipe[recipe];
}

static void finish(void)
{
    phase = PHASE_IDLE;
    Console_Print(MSG_LOG, "RECIPE %u done (%u cycles)", static_cast<unsigned>(recipe),
                  static_cast<unsigned>(completed));
    machine_stop(false); // las salidas quedan como las dejó la receta
}

// Fallo de un paso: se detiene todo (paro seguro).
static void fail(const char *reason)
{
    if (phase == PHASE_IDLE)
        return;
    phase = PHASE_IDLE; // antes de machine_stop: su safe_stop vuelve a llamar a abort
    Console_Print(MSG_ERR, "RECIPE %u aborted at step %u: %s", static_cast<unsigned>(recipe),
                  static_cast<unsigned>(step + 1), reason);
    machine_stop(true);
}

static void advance(void)
{
    step++;
    if (step < current().count)
    {
        phase = PHASE_NEXT;
        return;
    }
    completed++;
    const uint16_t cycles = current().cycles;
    if (cycles != 0 && completed >= cycles)
    {
        finish();
        return;
    }
    step = 0;
    phase = PHASE_NEXT;
}

static void run_step(void)
{
    const RecipeConfig &r = current();
    if (step >= r.count)
    {
        fail("recipe changed");
        return;
    }
    const char *text = r.steps[step];
    Console_Print(MSG_DBG, "RECIPE %u step %u/%u: %s", static_cast<unsigned>(recipe),
                  static_cast<unsigned>(step + 1), static_cast<unsigned>(r.count), text);

    RecipeStep parsed;
    switch (recipe_parse_step(text, &parsed))
    {
    case STEP_COMMAND:
        phase = PHASE_WAIT_RESULT; // antes de encolar: el resultado llega por on_command
        if (!parser_submit_line(text, EVT_SRC_RECIPE))
            fail("command rejected");
        break;
    case STEP_WAIT_TIME:
    case STEP_WAIT_SENSOR:
    case STEP_WAIT_MOTOR:
        wait_step = parsed;
        wait_since = millis();
        phase = PHASE_WAITING;
        break;
    default:
        fail("invalid step");
        break;
    }
}

static bool wait_done(void)
{
    int32_t value = 0;
    switch (wait_step.kind)
    {
    case STEP_WAIT_TIME:
        return millis() - wait_since >= static_cast<uint32_t>(wait_step.value);
    case STEP_WAIT_SENSOR:
        return machine_get_param(DOMAIN_SENSOR, wait_step.id, PARAM_STATE, &value) && value == wait_step.value;
    case STEP_WAIT_MOTOR:
        return machine_get_param(DOMAIN_MOTOR, wait_step.id, PARAM_STATE, &value) && value == 0;
    default:
        return true;
    }
}

static void on_command(const Event &evt, CommandResult result)
{
    if (phase != PHASE_WAIT_RESULT || evt.source != EVT_SRC_RECIPE)
        return;
    if (result == CMD_OK)
        advance();
    else
        fail(result == CMD_BLOCKED ? "command blocked" : "command failed");
}

static void on_state_change(MachineState previous, MachineState current_state)
{
    (void)previous;
    if (phase != PHASE_IDLE && current_state != MS_RUNNING)
        recipe_runner_abort();
}

//------------------------------------------------------------
// API
//------------------------------------------------------------

void recipe_runner_init(void)
{
    phase = PHASE_IDLE;
    machine_add_command_listener(on_command);
    machine_add_state_listener(on_state_change);
}

bool recipe_runner_start(uint8_t id)
{
    if (phase != PHASE_IDLE || id >= CONFIG_RECIPE_COUNT ||
        machine_config_get()->recipe[id].count == 0 || machine_get_state() != MS_RUNNING)
        return false;
    recipe = id;
    step = 0;
    completed = 0;
    phase = PHASE_NEXT;
    Console_Print(MSG_LOG, "RECIPE %u started", static_cast<unsigned>(id));
    return true;
}

void recipe_runner_abort(void)
{
    if (phase == PHASE_IDLE)
        return;
    phase = PHASE_IDLE;
    Console_Print(MSG_LOG, "RECIPE %u stopped at step %u", static_cast<unsigned>(recipe),
                  static_cast<unsigned>(step + 1));
}

void recipe_runner_update(void)
{
    if (phase == PHASE_WAITING && wait_done())
        advance();
    if (phase == PHASE_NEXT)
        run_step(); // un paso por vuelta del loop
}

bool recipe_runner_active(void)
{
    return phase != PHASE_IDLE;
}

uint8_t recipe_runner_recipe(void)
{
    return recipe;
}

uint8_t recipe_runner_step(void)
{
    return phase == PHASE_IDLE ? 0 : static_cast<uint8_t>(step + 1);
}

uint16_t recipe_runner_cycle(void)
{
    return static_cast<uint16_t>(completed + 1);
}

#include "domain_recipe.h"

#include <stdio.h>
#include <string.h>

#include "config/machine_config.h"
#include "input/recipe/recipe_runner.h"
#include "lib/utils/utils.h"
#include "modules/console/console.h"
#include "modules/persistence/persistence.h"

static_assert(CONFIG_RECIPE_STEP_LEN == EVENT_TEXT_LEN, "Un paso debe caber en el texto de un comando");

static bool unsaved[CONFIG_RECIPE_COUNT];

static RecipeConfig &edit(uint8_t id)
{
    return machine_config_edit()->recipe[id];
}

static bool is_running(uint8_t id)
{
    return recipe_runner_active() && recipe_runner_recipe() == id;
}

static void print_step(uint8_t id, uint8_t index)
{
    Console_Print(MSG_OUT, "RECIPE %u %2u: %s", static_cast<unsigned>(id), static_cast<unsigned>(index + 1),
                  machine_config_get()->recipe[id].steps[index]);
}

static void print_recipe(uint8_t id)
{
    const RecipeConfig &r = machine_config_get()->recipe[id];
    char status[40] = "";
    if (is_running(id))
        snprintf(status, sizeof(status), " RUNNING step %u cycle %u", static_cast<unsigned>(recipe_runner_step()),
                 static_cast<unsigned>(recipe_runner_cycle()));
    Console_Print(MSG_OUT, "RECIPE %u STEPS=%u CYCLES=%u%s%s", static_cast<unsigned>(id),
                  static_cast<unsigned>(r.count), static_cast<unsigned>(r.cycles), status,
                  unsaved[id] ? " UNSAVED" : "");
    for (uint8_t i = 0; i < r.count; i++)
        print_step(id, i);
}

static void changed(uint8_t id)
{
    unsaved[id] = true;
}

// Comprueba el texto de un paso (el motivo lo imprime recipe_parse_step).
static bool valid_step(const char *text)
{
    return recipe_parse_step(text, nullptr) != STEP_INVALID;
}

static void set_add(uint8_t id, const char *text)
{
    RecipeConfig &r = edit(id);
    if (r.count >= CONFIG_RECIPE_STEPS)
    {
        Console_Print(MSG_ERR, "RECIPE %u is full (%u steps)", static_cast<unsigned>(id),
                      static_cast<unsigned>(CONFIG_RECIPE_STEPS));
        return;
    }
    if (!valid_step(text))
        return;
    utils_strcopy_safe(r.steps[r.count], text, CONFIG_RECIPE_STEP_LEN);
    r.count++;
    changed(id);
    print_step(id, r.count - 1);
}

static void set_step(uint8_t id, int32_t n, const char *text)
{
    RecipeConfig &r = edit(id);
    if (n < 1 || n > r.count)
    {
        Console_Print(MSG_ERR, "RECIPE %u: step %ld does not exist", static_cast<unsigned>(id), static_cast<long>(n));
        return;
    }
    if (!valid_step(text))
        return;
    utils_strcopy_safe(r.steps[n - 1], text, CONFIG_RECIPE_STEP_LEN);
    changed(id);
    print_step(id, static_cast<uint8_t>(n - 1));
}

static void set_insert(uint8_t id, int32_t n, const char *text)
{
    RecipeConfig &r = edit(id);
    if (n < 1 || n > r.count + 1)
    {
        Console_Print(MSG_ERR, "RECIPE %u: insert position 1..%u", static_cast<unsigned>(id),
                      static_cast<unsigned>(r.count + 1));
        return;
    }
    if (r.count >= CONFIG_RECIPE_STEPS)
    {
        Console_Print(MSG_ERR, "RECIPE %u is full (%u steps)", static_cast<unsigned>(id),
                      static_cast<unsigned>(CONFIG_RECIPE_STEPS));
        return;
    }
    if (!valid_step(text))
        return;
    memmove(r.steps[n], r.steps[n - 1], (r.count - (n - 1)) * sizeof(r.steps[0]));
    utils_strcopy_safe(r.steps[n - 1], text, CONFIG_RECIPE_STEP_LEN);
    r.count++;
    changed(id);
    print_step(id, static_cast<uint8_t>(n - 1));
}

static void set_delete(uint8_t id, int32_t n)
{
    RecipeConfig &r = edit(id);
    if (n == 0)
    {
        memset(r.steps, 0, sizeof(r.steps));
        r.count = 0;
        changed(id);
        Console_Print(MSG_OUT, "RECIPE %u cleared", static_cast<unsigned>(id));
        return;
    }
    if (n > r.count)
    {
        Console_Print(MSG_ERR, "RECIPE %u: step %ld does not exist", static_cast<unsigned>(id), static_cast<long>(n));
        return;
    }
    memmove(r.steps[n - 1], r.steps[n], (r.count - n) * sizeof(r.steps[0]));
    r.count--;
    memset(r.steps[r.count], 0, sizeof(r.steps[0]));
    changed(id);
    Console_Print(MSG_OUT, "RECIPE %u step %ld deleted (%u left)", static_cast<unsigned>(id), static_cast<long>(n),
                  static_cast<unsigned>(r.count));
}

static void handle_set(const Event &evt)
{
    const uint8_t id = evt.id;
    if (evt.param == PARAM_STATE)
    {
        Console_Print(MSG_ERR, "RECIPE: STATE is read-only (use START / STOP)");
        return;
    }
    if (is_running(id))
    {
        Console_Print(MSG_ERR, "RECIPE %u is running: STOP it before editing", static_cast<unsigned>(id));
        return;
    }
    switch (evt.param)
    {
    case PARAM_ADD:
        set_add(id, evt.val_string);
        break;
    case PARAM_STEP:
        set_step(id, evt.value, evt.val_string);
        break;
    case PARAM_INSERT:
        set_insert(id, evt.value, evt.val_string);
        break;
    case PARAM_DELETE:
        set_delete(id, evt.value);
        break;
    case PARAM_CYCLES:
        edit(id).cycles = static_cast<uint16_t>(evt.value);
        changed(id);
        Console_Print(MSG_OUT, "RECIPE %u CYCLES=%ld", static_cast<unsigned>(id), static_cast<long>(evt.value));
        break;
    default:
        Console_Print(MSG_ERR, "Usage: SET RECIPE <n> ADD \"step\" | STEP|INSERT <i> \"step\" | DELETE <i> | CYCLES <c>");
        break;
    }
}

static void handle_start(uint8_t id)
{
    if (recipe_runner_active())
    {
        Console_Print(MSG_ERR, "RECIPE %u is already running", static_cast<unsigned>(recipe_runner_recipe()));
        return;
    }
    if (machine_config_get()->recipe[id].count == 0)
    {
        Console_Print(MSG_ERR, "RECIPE %u is empty", static_cast<unsigned>(id));
        return;
    }
    if (!machine_start())
    {
        Console_Print(MSG_ERR, "START RECIPE needs IDLE (now %s)", machine_state_name(machine_get_state()));
        return;
    }
    recipe_runner_start(id);
}

void machine_recipe_handle(const Event &evt)
{
    const uint8_t id = evt.id;
    if (id >= CONFIG_RECIPE_COUNT)
        return;

    switch (evt.type)
    {
    case EVT_GET:
        print_recipe(id); // GET RECIPE n STATE|STEP|CYCLES lo responde el núcleo
        break;
    case EVT_SET:
        handle_set(evt);
        break;
    case EVT_SAVE:
        machine_config_mark_dirty();
        if (machine_config_save())
            unsaved[id] = false;
        break;
    case EVT_START:
        handle_start(id);
        break;
    case EVT_STOP:
        if (is_running(id))
            machine_stop(true); // su safe_stop detiene el ejecutor
        else
            Console_Print(MSG_ERR, "RECIPE %u is not running", static_cast<unsigned>(id));
        break;
    default:
        Console_Print(MSG_ERR, "RECIPE: command not supported");
        break;
    }
}

static bool recipe_get(uint8_t id, ParamType param, int32_t *out)
{
    if (id >= CONFIG_RECIPE_COUNT)
        return false;
    switch (param)
    {
    case PARAM_STATE:
        *out = is_running(id) ? 1 : 0;
        return true;
    case PARAM_STEP:
        *out = is_running(id) ? recipe_runner_step() : 0;
        return true;
    case PARAM_CYCLES:
        *out = machine_config_get()->recipe[id].cycles;
        return true;
    default:
        return false;
    }
}

static void recipe_safe_stop(void)
{
    recipe_runner_abort();
}

static const DomainOps RECIPE_OPS = {machine_recipe_handle, recipe_get, recipe_safe_stop};

const DomainOps *domain_recipe_ops(void)
{
    return &RECIPE_OPS;
}

void domain_recipe_init(void)
{
    memset(unsaved, 0, sizeof(unsaved));
    // Una receta guardada con valores imposibles se vacía (en RAM).
    for (uint8_t i = 0; i < CONFIG_RECIPE_COUNT; i++)
    {
        RecipeConfig &r = edit(i);
        if (r.count > CONFIG_RECIPE_STEPS)
        {
            Console_Print(MSG_ERR, "RECIPE %u: invalid stored config, emptied", static_cast<unsigned>(i));
            config_defaults_recipe(machine_config_edit(), i);
        }
        for (uint8_t s = 0; s < CONFIG_RECIPE_STEPS; s++)
            r.steps[s][CONFIG_RECIPE_STEP_LEN - 1] = '\0';
    }
    recipe_runner_init();
}

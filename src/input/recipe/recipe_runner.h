#pragma once

#include <stdint.h>

// Ejecutor de recetas: lanza los pasos de una receta uno tras otro, como si se
// escribieran por la consola (origen EVT_SRC_RECIPE), y espera a cada uno.
//
// Un paso es un comando de consola o una espera:
//   WAIT <ms>                    pausa (0..3600000 ms)
//   WAIT SENSOR <id> <0|1>       hasta que el sensor tenga ese estado
//   WAIT MOTOR <id>              hasta que el motor termine (estado IDLE)
//
// - Un comando pasa al siguiente paso cuando la FSM lo da por ejecutado (OK);
//   si falla, la receta se aborta con paro seguro.
// - Al terminar los ciclos la máquina vuelve a IDLE sin tocar las salidas.
// - STOP, FAULT y E-STOP la detienen (recipe_runner_abort desde safe_stop) y
//   cualquier salida de RUNNING también.
// Las recetas se leen de la configuración (machine_config_get()->recipe).

typedef enum
{
    STEP_INVALID = 0,
    STEP_COMMAND,
    STEP_WAIT_TIME,
    STEP_WAIT_SENSOR,
    STEP_WAIT_MOTOR
} RecipeStepKind;

typedef struct
{
    RecipeStepKind kind;
    uint8_t id;    // sensor o motor
    int32_t value; // ms o estado esperado
} RecipeStep;

#define RECIPE_MAX_WAIT_MS 3600000L

// Analiza un paso. Los comandos se validan igual que en la consola y se
// rechazan los que no caben en una receta (globales, RECIPE, HELP, FACTORY).
// Si no es válido imprime el motivo y devuelve STEP_INVALID.
RecipeStepKind recipe_parse_step(const char *text, RecipeStep *out);

void recipe_runner_init(void);           // tras machine_init(): se suscribe a la FSM
bool recipe_runner_start(uint8_t recipe); // la máquina ya debe estar en RUNNING
void recipe_runner_abort(void);           // detiene sin tocar la FSM (desde safe_stop)
void recipe_runner_update(void);          // antes de machine_update()

bool recipe_runner_active(void);
uint8_t recipe_runner_recipe(void); // receta en marcha
uint8_t recipe_runner_step(void);   // paso en curso, 1..n (0 si no hay receta en marcha)
uint16_t recipe_runner_cycle(void); // ciclo en curso, 1..

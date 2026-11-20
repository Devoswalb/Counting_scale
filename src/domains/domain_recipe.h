#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio RECIPE: recetas de pasos (comandos de consola y esperas).
//
//   GET RECIPE <n>                    lista los pasos, ciclos y estado
//   SET RECIPE <n> ADD "paso"         añade un paso al final
//   SET RECIPE <n> STEP <i> "paso"    sustituye el paso i
//   SET RECIPE <n> INSERT <i> "paso"  inserta antes del paso i
//   SET RECIPE <n> DELETE <i>         borra el paso i (0 = todos)
//   SET RECIPE <n> CYCLES <c>         ciclos por ejecución (0 = sin fin)
//   SAVE RECIPE <n>                   guarda la receta en la NVS
//   START RECIPE <n>                  la ejecuta (exige IDLE; pasa a RUNNING)
//   STOP RECIPE <n>                   la detiene (como STOP: paro seguro)
//
// Pasos: ver input/recipe/recipe_runner.h. Cada paso se valida al escribirlo.
// Las ediciones quedan en RAM hasta SAVE (GET las marca como UNSAVED) y no se
// admiten sobre la receta en marcha.

void domain_recipe_init(void); // tras machine_init y persistence_init

const DomainOps *domain_recipe_ops(void);

void machine_recipe_handle(const Event &evt);

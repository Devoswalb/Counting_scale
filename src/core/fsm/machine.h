#pragma once

#include <stdint.h>
#include <stdbool.h>

#include "core/model/event_types.h"
#include "core/model/domain_types.h"
#include "core/model/param_types.h"

// Estados globales de la máquina.
typedef enum
{
    MS_IDLE = 0, // lista, sin proceso en marcha
    MS_RUNNING,  // proceso en marcha
    MS_FAULT,    // fallo: salidas en estado seguro hasta RESET
    MS_ESTOP,    // parada de emergencia: salidas en estado seguro hasta liberar + RESET
    MS_COUNT
} MachineState;

typedef enum
{
    FAULT_NONE = 0,
    FAULT_CONFIG,      // tabla de capacidades inválida
    FAULT_STORAGE,     // almacenamiento no disponible
    FAULT_HW,          // fallo de hardware notificado por un módulo
    FAULT_COUNT
} FaultCode;

// Operaciones que cada dominio registra en el núcleo.
// El núcleo no conoce los módulos: solo llama a estas funciones.
typedef struct
{
    // Ejecuta un evento ya validado (obligatorio).
    void (*handle)(const Event &evt);

    // Lectura numérica de un parámetro (opcional). Devuelve false si no aplica.
    bool (*get)(uint8_t id, ParamType param, int32_t *out);

    // Lleva las salidas del dominio a estado seguro (opcional).
    void (*safe_stop)(void);
} DomainOps;

typedef void (*MachineStateListener)(MachineState previous, MachineState current);

// Resultado de un comando (todos los eventos salvo las teclas):
//   CMD_OK       ejecutado sin errores
//   CMD_ERROR    el dominio informó de un error
//   CMD_BLOCKED  rechazado por el estado (FAULT / E-STOP)
// Un comando de la consola (serie o red) que termina en CMD_OK sin haber
// respondido nada recibe "OK".
typedef enum
{
    CMD_OK = 0,
    CMD_ERROR,
    CMD_BLOCKED
} CommandResult;

typedef void (*CommandListener)(const Event &evt, CommandResult result);
bool machine_add_command_listener(CommandListener listener); // UI, recetas

void machine_init(void);
void machine_update(void);

void machine_register_domain(DomainType domain, const DomainOps *ops);
bool machine_add_state_listener(MachineStateListener listener);

bool machine_get_param(DomainType domain, uint8_t id, ParamType param, int32_t *out);

MachineState machine_get_state(void);
FaultCode machine_get_fault(void);
const char *machine_state_name(MachineState state);
const char *machine_fault_name(FaultCode fault);

// Entradas de seguridad para los módulos.
void machine_raise_fault(FaultCode fault);
void machine_set_estop(bool active);

// Lleva todos los dominios registrados a estado seguro, sin cambiar el estado.
void machine_safe_stop_all(void);

// IDLE → RUNNING (lo que hace START). Devuelve false en cualquier otro estado.
bool machine_start(void);
// RUNNING → IDLE (lo que hace STOP, que además pide safe_stop = true).
void machine_stop(bool safe_stop);

// Comando FACTORY: la FSM lo rechaza en RUNNING y, en los demás estados
// (también FAULT y E-STOP), lo pasa a este manejador (lo registra app_init).
typedef void (*FactoryHandler)(DomainType domain); // DOMAIN_SYSTEM = todo
void machine_set_factory_handler(FactoryHandler handler);

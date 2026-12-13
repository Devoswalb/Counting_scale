#include "core/fsm/machine.h"

#include <stddef.h>
#include "core/event/event_queue.h"
#include "core/help/command_help.h"
#include "core/model/names.h"
#include "modules/console/console.h"

#define MAX_STATE_LISTENERS 4
#define MAX_COMMAND_LISTENERS 4
#define EVENTS_PER_UPDATE 4

static const DomainOps *domain_ops[DOMAIN_COUNT];
static MachineStateListener listeners[MAX_STATE_LISTENERS];
static uint8_t listener_count = 0;
static FactoryHandler factory_handler = nullptr;
static CommandListener command_listeners[MAX_COMMAND_LISTENERS];
static uint8_t command_listener_count = 0;

static MachineState state = MS_IDLE;
static FaultCode fault = FAULT_NONE;
static bool estop_active = false;

static const char *const STATE_NAMES[MS_COUNT] = {"IDLE", "RUNNING", "FAULT", "E-STOP"};
static const char *const FAULT_NAMES[FAULT_COUNT] = {"NONE", "CONFIG", "STORAGE", "HW"};

//------------------------------------------------------------
// Estado
//------------------------------------------------------------

static void set_state(MachineState next)
{
    if (next == state)
        return;

    const MachineState previous = state;
    state = next;
    Console_Print(MSG_LOG, "STATE %s -> %s", STATE_NAMES[previous], STATE_NAMES[next]);

    for (uint8_t i = 0; i < listener_count; i++)
        listeners[i](previous, next);
}

static void all_domains_safe_stop(void)
{
    for (uint8_t d = 0; d < DOMAIN_COUNT; d++)
    {
        if (domain_ops[d] && domain_ops[d]->safe_stop)
            domain_ops[d]->safe_stop();
    }
}

void machine_raise_fault(FaultCode code)
{
    if (state == MS_ESTOP)
    {
        // La parada de emergencia tiene prioridad; se recuerda el fallo.
        if (fault == FAULT_NONE)
            fault = code;
        return;
    }

    fault = code;
    all_domains_safe_stop();
    Console_Print(MSG_ERR, "FAULT %s", FAULT_NAMES[code]);
    set_state(MS_FAULT);
}

void machine_set_estop(bool active)
{
    if (active == estop_active)
        return;

    estop_active = active;

    if (active)
    {
        all_domains_safe_stop();
        Console_Print(MSG_ERR, "E-STOP activated");
        set_state(MS_ESTOP);
    }
    else
    {
        // Liberar el pulsador no rearma la máquina: hace falta RESET.
        Console_Print(MSG_LOG, "E-STOP released, send RESET");
    }
}

//------------------------------------------------------------
// Dominio SYSTEM: comandos globales
//------------------------------------------------------------

static void print_status(void)
{
    Console_Print(MSG_OUT, "STATE=%s FAULT=%s ESTOP=%s DROPPED_EVENTS=%u",
                  STATE_NAMES[state], FAULT_NAMES[fault],
                  estop_active ? "ACTIVE" : "OK",
                  static_cast<unsigned>(eventQueue_dropped()));
}

static void system_handle(const Event &evt)
{
    switch (evt.type)
    {
    case EVT_START:
        if (!machine_start())
            Console_Print(MSG_ERR, "START not allowed in %s", STATE_NAMES[state]);
        break;

    case EVT_STOP:
        machine_stop(true);
        break;

    case EVT_RESET:
        if (estop_active)
        {
            Console_Print(MSG_ERR, "RESET rejected: E-STOP still active");
            break;
        }
        if (state == MS_FAULT || state == MS_ESTOP)
        {
            fault = FAULT_NONE;
            set_state(MS_IDLE);
        }
        break;

    case EVT_GET:
        print_status();
        break;

    default:
        Console_Print(MSG_ERR, "SYSTEM: command not supported");
        break;
    }
}

//------------------------------------------------------------
// Despacho de eventos
//------------------------------------------------------------

// En FAULT y E-STOP solo se aceptan consultas, paradas, la interfaz, el reloj,
// los sensores, la consola, la pantalla inicial, editar recetas (no mueven
// nada; arrancar una receta exige IDLE) y RESET.
static bool is_allowed_in_safe_state(const Event &evt)
{
    if (evt.domain == DOMAIN_MENU || evt.domain == DOMAIN_CLOCK ||
        evt.domain == DOMAIN_SENSOR || evt.domain == DOMAIN_CONSOLE ||
        evt.domain == DOMAIN_SPLASH || evt.domain == DOMAIN_RECIPE || evt.domain == DOMAIN_WIFI ||
        evt.domain == DOMAIN_COUNTER || evt.domain == DOMAIN_SCALE || evt.domain == DOMAIN_SAMPLE ||
        evt.domain == DOMAIN_LOG || evt.domain == DOMAIN_PACK || evt.domain == DOMAIN_BULK ||
        evt.domain == DOMAIN_POWER ||
        evt.type == EVT_KEY_PRESS)
        return true;

    switch (evt.type)
    {
    case EVT_GET:
    case EVT_STOP:
    case EVT_RESET:
        return true;
    default:
        return false;
    }
}

static bool print_generic_get(const Event &evt)
{
    if (evt.type != EVT_GET || evt.param == PARAM_UNKNOW)
        return false;

    int32_t value;
    if (!machine_get_param(evt.domain, evt.id, evt.param, &value))
        return false;

    Console_Print(MSG_OUT, "%s %u %s=%ld",
                  domain_toString(evt.domain),
                  static_cast<unsigned>(evt.id),
                  param_toString(evt.param),
                  static_cast<long>(value));
    return true;
}

// Devuelve false si el estado impide el evento.
static bool dispatch_event(const Event &evt)
{
    // La ayuda solo imprime: se acepta en cualquier estado, también en FAULT y E-STOP.
    if (evt.type == EVT_HELP)
    {
        command_help_print(evt.domain);
        return true;
    }

    // Restablecer la configuración no mueve nada, pero no se hace con el
    // proceso en marcha. En FAULT puede ser justo lo que repara el arranque.
    if (evt.type == EVT_FACTORY)
    {
        if (state == MS_RUNNING)
            Console_Print(MSG_ERR, "FACTORY not allowed in RUNNING: send STOP");
        else if (factory_handler)
            factory_handler(evt.domain);
        else
            Console_Print(MSG_ERR, "FACTORY not available");
        return true;
    }

    if ((state == MS_FAULT || state == MS_ESTOP) && !is_allowed_in_safe_state(evt))
    {
        Console_Print(MSG_ERR, "Blocked in %s: send RESET", STATE_NAMES[state]);
        return false;
    }

    if (evt.domain == DOMAIN_SYSTEM)
        system_handle(evt);
    else if (evt.domain >= DOMAIN_COUNT || !domain_ops[evt.domain])
        Console_Print(MSG_ERR, "No handler for domain %s", domain_toString(evt.domain));
    else if (!print_generic_get(evt))
        domain_ops[evt.domain]->handle(evt);
    return true;
}

// Ejecuta el evento y clasifica el resultado por los mensajes que produjo.
static void machine_handle_event(const Event &evt)
{
    const uint32_t errors = Console_MessageCount(MSG_ERR);
    const uint32_t outputs = Console_MessageCount(MSG_OUT);

    CommandResult result = CMD_BLOCKED;
    if (dispatch_event(evt))
        result = Console_MessageCount(MSG_ERR) != errors ? CMD_ERROR : CMD_OK;

    if (evt.type == EVT_KEY_PRESS)
        return;

    // Confirmación para la consola cuando el comando no respondió nada.
    const bool from_console = evt.source == EVT_SRC_SERIAL || evt.source == EVT_SRC_NET;
    if (from_console && result == CMD_OK && Console_MessageCount(MSG_OUT) == outputs)
        Console_Print(MSG_OUT, "OK");

    for (uint8_t i = 0; i < command_listener_count; i++)
        command_listeners[i](evt, result);
}

//------------------------------------------------------------
// API
//------------------------------------------------------------

void machine_init(void)
{
    state = MS_IDLE;
    fault = FAULT_NONE;
    estop_active = false;
}

void machine_update(void)
{
    Event evt;

    for (uint8_t i = 0; i < EVENTS_PER_UPDATE && eventQueue_pop(&evt); i++)
        machine_handle_event(evt);
}

void machine_register_domain(DomainType domain, const DomainOps *ops)
{
    if (domain < DOMAIN_COUNT && domain != DOMAIN_SYSTEM && ops && ops->handle)
        domain_ops[domain] = ops;
    else
        Console_Print(MSG_ERR, "Invalid domain registration %d", domain);
}

void machine_safe_stop_all(void)
{
    all_domains_safe_stop();
}

bool machine_add_command_listener(CommandListener listener)
{
    if (!listener || command_listener_count >= MAX_COMMAND_LISTENERS)
        return false;
    command_listeners[command_listener_count++] = listener;
    return true;
}

bool machine_start(void)
{
    if (state != MS_IDLE)
        return false;
    set_state(MS_RUNNING);
    return true;
}

void machine_stop(bool safe_stop)
{
    if (safe_stop)
        all_domains_safe_stop();
    if (state == MS_RUNNING)
        set_state(MS_IDLE);
}

void machine_set_factory_handler(FactoryHandler handler)
{
    factory_handler = handler;
}

bool machine_add_state_listener(MachineStateListener listener)
{
    if (!listener || listener_count >= MAX_STATE_LISTENERS)
        return false;

    listeners[listener_count++] = listener;
    return true;
}

bool machine_get_param(DomainType domain, uint8_t id, ParamType param, int32_t *out)
{
    if (domain >= DOMAIN_COUNT || param >= PARAM_COUNT || !out)
        return false;

    const DomainOps *ops = domain_ops[domain];
    return ops && ops->get && ops->get(id, param, out);
}

MachineState machine_get_state(void)
{
    return state;
}

FaultCode machine_get_fault(void)
{
    return fault;
}

const char *machine_state_name(MachineState s)
{
    return s < MS_COUNT ? STATE_NAMES[s] : "?";
}

const char *machine_fault_name(FaultCode f)
{
    return f < FAULT_COUNT ? FAULT_NAMES[f] : "?";
}

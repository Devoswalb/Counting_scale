# Ciclo completo de un comando

Ejemplo: por la consola serie se escribe

    SET MOTOR 0 SPEED 800

y el motor 0 pasa a moverse (o se moverá) a 800 pasos/s.


1) Entrada serie — input/serial/serial_if.cpp
   serial_update() acumula caracteres hasta CR/LF (máx. 127), atiende el
   borrado y las flechas (ANSI → teclas del menú) y, con la línea completa:
     - Console_RequestPrompt(): el ">> " se mostrará tras la respuesta
     - parser_parse_line(línea)

2) Tokenizar — input/command/parser.cpp: tokenize()
   Separa por espacios/tabuladores; respeta "texto entre comillas".
   Límites: 8 tokens, 31 caracteres por token. Cualquier error rechaza la
   línea entera con [ERR].
     ["SET", "MOTOR", "0", "SPEED", "800"]

3) Clasificar (lexer) — input/command/clasifer.cpp: classify_tokens()
   Cada palabra, sin distinguir mayúsculas, se busca en las tablas de nombres
   de core/model/names.cpp (las mismas que usa la consola para imprimir):
     SET   → TOKEN_CMD    EVT_SET
     MOTOR → TOKEN_DOMAIN DOMAIN_MOTOR
     0     → TOKEN_NUMBER 0
     SPEED → TOKEN_PARAM  PARAM_SPEED
     800   → TOKEN_NUMBER 800
   Lo que no es palabra reservada ni número es TOKEN_STRING (hasta 40 caracteres).

4) Estructura (parser) — input/command/evaluator.cpp: evaluate_command()
   Solo comprueba la forma, según el número de tokens:
     1  CMD                       GET | START | STOP | RESET | HELP | FACTORY
     2  CMD DOMAIN                HELP MOTOR | FACTORY MOTOR
     3  CMD DOMAIN id             START OUT 0
     4  CMD DOMAIN id valor       SAVE CUSTOM 3 "texto"
     5  CMD DOMAIN id PARAM valor SET MOTOR 0 SPEED 800
     6  CMD DOMAIN id PARAM n texto  SET RECIPE 0 STEP 3 "WAIT 500"
   Construye el Event:
     type=EVT_SET domain=DOMAIN_MOTOR id=0 param=PARAM_SPEED value=800
   (un número final también queda en val_string como texto)

5) Semántica — core/model/semantic_validator.cpp: validate_semantics()
   Contra la tabla de capacidades (core/model/domain_capabilities.cpp):
     - ¿MOTOR admite SET?            supported_cmds_mask
     - ¿MOTOR tiene SPEED?           supported_params_mask
     - ¿800 dentro de 1..50000?      param_ranges[PARAM_SPEED]
     - ¿id 0 dentro de 0..1?         id_range
   Si falla: "[ERR] E <motivo>" y el evento no se encola.

6) Cola — core/event/event_queue.cpp
   Se marca el origen (evt.source = EVT_SRC_SERIAL; el menú usa EVT_SRC_UI y
   las recetas EVT_SRC_RECIPE) y se hace eventQueue_push(evt).

7) FSM — core/fsm/machine.cpp
   machine_update() saca hasta 4 eventos por vuelta del loop.
   machine_handle_event() → dispatch_event():
     - HELP: imprime la ayuda (cualquier estado)
     - FACTORY: rechazado en RUNNING; si no, al manejador de domain_factory
     - En FAULT / E-STOP solo pasan consultas, STOP, RESET, MENU, CLOCK,
       SENSOR, CONSOLE y SPLASH; el resto: "[ERR] Blocked in FAULT: send RESET"
     - Dominio SYSTEM (comando de una palabra): lo resuelve la propia FSM
     - GET con parámetro: lo responde la FSM con ops->get ("MOTOR 0 SPEED=800")
     - Resto: domain_ops[DOMAIN_MOTOR]->handle(evt)
   Después clasifica el resultado por los mensajes que produjo:
     CMD_OK / CMD_ERROR / CMD_BLOCKED
     - origen consola, CMD_OK y sin respuesta → imprime "OK"
     - se avisa al oyente registrado (la UI muestra en la LCD los comandos
       del menú bloqueados o rechazados)

8) Dominio — domains/domain_motor.cpp
   machine_motor_handle() → handle_set() → motor_set_speed(0, 800)
   Traduce el evento a llamadas del módulo. Si el módulo rechaza el valor,
   el dominio imprime [ERR] con la causa.

9) Módulo — modules/motor/motor.cpp
   motor_set_speed() valida y guarda la velocidad; si el motor está en
   marcha la aplica: apply_motion() + stepper_drv_apply().

10) Driver — drivers/stepper/stepper_driver.cpp
   Envuelve FastAccelStepper: genera los pasos por hardware (sin bloquear
   el loop).

11) Respuesta
       >> SET MOTOR 0 SPEED 800
       OK
       >>
   (SAVE MOTOR 0 la guardaría en la NVS para el siguiente arranque.)


Resumen

    Texto (CLI) / menú
       ↓
    tokenize()                 parser.cpp
       ↓
    classify_tokens()          clasifer.cpp     palabras de names.cpp
       ↓
    evaluate_command()         evaluator.cpp    forma
       ↓
    validate_semantics()       semantic_validator.cpp + domain_capabilities.cpp
       ↓
    eventQueue_push()          event_queue.cpp
       ↓
    machine_update()           machine.cpp      estado, despacho, OK/ERR
       ↓
    Dominio                    domains/
       ↓
    Módulo                     modules/
       ↓
    Driver                     drivers/

Cómo agregar Commands, Domains y Params sin romper el sistema

Recorrido de un comando paso a paso: ver "ciclo completo command.mk".

    Texto → tokenize() → classify_tokens() → evaluate_command()
          → validate_semantics() → eventQueue_push() → FSM → dominio → módulo

Capa        Responsabilidad                      Dónde
Lexer       Texto → Token                        input/command/clasifer.cpp
Parser      Forma del comando (nº de tokens)     input/command/evaluator.cpp
Semántica   Comando, parámetro, rango, id        core/model/semantic_validator.cpp
                                                 core/model/domain_capabilities.cpp
Ejecución   Estado de la máquina y despacho      core/fsm/machine.cpp
            Traducir a llamadas del módulo       domains/domain_<x>.cpp

El lexer ya NO se toca: reconoce las palabras con las tablas de nombres de
core/model/names.cpp. Añadir el nombre allí basta para escribirlo y para que
la consola lo muestre igual.


1) NUEVO DOMAIN (ejemplo: PUMP)

  a. core/model/domain_types.h
     Añadir DOMAIN_PUMP antes de DOMAIN_COUNT.

  b. core/model/names.cpp
     Añadir "PUMP" en DOMAIN_NAMES, en la misma posición que el enum.
     (un static_assert comprueba que haya un nombre por dominio)

  c. core/model/domain_capabilities.cpp
     Añadir su fila: comandos (supported_cmds_mask), parámetros
     (supported_params_mask), rango de cada parámetro y rango de ids.
     - Inicializadores designados EN ORDEN del enum, sin saltos: listar con
       PARAM_UNUSED los parámetros intermedios que no use (GCC lo exige).
     - Un parámetro sin rango (has_range = false) es de texto: lo valida el dominio.
     - La tabla debe tener una fila por dominio: si no, al arrancar se
       imprime "Domain table size mismatch" y la máquina pasa a FAULT CONFIG.

  d. domains/domain_pump.h/.cpp
     Implementar DomainOps:
       handle(evt)            obligatorio: ejecuta el evento ya validado
       get(id, param, &out)   opcional: lecturas numéricas (GET ... PARAM,
                              menú en vivo)
       safe_stop()            opcional: salidas a estado seguro (FAULT,
                              E-STOP, STOP)
     Ejemplos sencillos: domain_console.cpp, domain_splash.cpp.

  e. app/app_init.cpp
     machine_register_domain(DOMAIN_PUMP, domain_pump_ops());
     y, si tiene configuración guardada, domain_pump_init() tras persistence_init().

  f. core/fsm/machine.cpp  (solo si debe funcionar en FAULT / E-STOP)
     is_allowed_in_safe_state(): solo para dominios que no mueven nada.

  g. core/help/command_help.cpp
     Fila en DOMAIN_HELP: descripción, parámetros de solo lectura y ejemplos.
     Comandos, ids y rangos los toma solos de la tabla de capacidades.

  h. Configuración persistente (si la tiene)
     - config/machine_config.h: struct, campo en MachineConfig,
       CONFIG_VER_PUMP y config_defaults_pump()
     - config/machine_config.cpp: valores por defecto y llamada en
       machine_config_set_defaults()
     - modules/persistence/persistence.cpp: fila en SECTIONS (clave NVS de
       máx. 15 caracteres) y en el static_assert de tamaño
     - domains/domain_factory.cpp: fila en SECTION_OF para FACTORY PUMP
     - Al cambiar el formato de la sección, subir SOLO su CONFIG_VER_*.
       Añadir filas al final de una tabla no requiere cambiar la versión.

  i. Menú de la LCD (opcional)
     modules/ui/menu_table.cpp: filas con id único y parent del submenú.


2) NUEVO COMMAND (ejemplo: TOGGLE)

  a. core/model/event_types.h + event_types.cpp
     EVT_TOGGLE antes de EVT_COUNT y su texto en EventType_str.
     EVT_COUNT debe ser <= 32 (máscaras BIT32).

  b. core/model/names.cpp
     Añadir {EVT_TOGGLE, "TOGGLE"} en COMMAND_WORDS.

  c. input/command/evaluator.cpp
     Solo si usa una forma nueva. Las formas de 1, 3, 4 y 5 tokens ya existen.

  d. core/model/domain_capabilities.cpp
     BIT32(EVT_TOGGLE) en los dominios que lo admitan (comandos: 32 bits).

  e. Ejecución
     Comando de dominio: en el handle() de cada dominio.
     Comando global (una palabra, DOMAIN_SYSTEM): system_handle() en machine.cpp.

  f. HELP: si es de dominio, añadirlo a LISTED_CMDS en command_help.cpp; si es
     global, una línea en print_overview().


3) NUEVO PARAM (ejemplo: FLOW)

  a. core/model/param_types.h
     PARAM_FLOW antes de PARAM_COUNT. Las máscaras de parámetros son de 64 bits
     (BIT64): PARAM_COUNT < 64, hoy 32; un static_assert lo comprueba.

  b. core/model/names.cpp
     "FLOW" en PARAM_NAMES, en la misma posición.

  c. core/model/domain_capabilities.cpp
     En cada dominio que lo use: BIT64(PARAM_FLOW) en la máscara y su rango
     [PARAM_FLOW] = {.min, .max, .max_step, .has_range = true}.
     max_step = paso máximo del encoder al editarlo desde el menú.
     Un rango definido en un dominio que no lo admite hace fallar la
     validación de la tabla al arrancar ("Range defined but param not supported").

  d. Dominio: atenderlo en handle() (SET) y en get() (lectura).


4) DÓNDE VA CADA VALIDACIÓN

  Validación                         Dónde
  Caracteres, longitud, comillas     tokenize()
  Tipo de token y orden              evaluate_command()
  Comando / parámetro admitido       validate_semantics()
  Rango numérico, id                 validate_semantics()
  Estado de la máquina               machine.cpp
  Texto, reglas entre valores        dominio (p. ej. LOW <= HIGH, ASCII)
  Límites físicos, hardware          módulo

  Nunca validar rangos en el parser; nunca duplicar validaciones.


5) RESPUESTAS POR CONSOLA

  - Respuesta a un comando: Console_Print(MSG_OUT, ...) (sale siempre).
  - Error: MSG_ERR. La FSM lo cuenta: el comando queda como CMD_ERROR y no
    recibe "OK".
  - Comando correcto sin respuesta propia: la FSM añade "OK".
  - Eventos y trazas: MSG_LOG / MSG_DBG (según SET CONSOLE 0 LEVEL).


6) CHECKLIST ANTES DE COMMIT

  ☐ Enum actualizado y *_COUNT al final
  ☐ Nombre en names.cpp (mismo orden que el enum)
  ☐ Tabla de capacidades (máscaras y rangos)
  ☐ Dominio: handle / get / safe_stop y registro en app_init
  ☐ HELP (descripción y ejemplos)
  ☐ Persistencia, FACTORY y menú si aplica
  ☐ Pruebas: python tools/run_native_tests.py
  ☐ Compila sin avisos propios: pio run -e esp32dev


7) EJEMPLO

  SET MOTOR 1 SPEED 3000

  Lexer      → CMD DOMAIN NUMBER PARAM NUMBER
  Parser     → forma de 5 tokens válida
  Semántica  → MOTOR admite SET y SPEED; 3000 en 1..50000; id 1 en 0..1
  FSM        → estado permite el comando → domain_motor
  Dominio    → motor_set_speed(1, 3000)
  Consola    → OK


8) PRINCIPIOS

  Parser solo valida estructura. Semántica valida coherencia. FSM decide si
  el estado lo permite y despacha. El dominio traduce; el módulo ejecuta.
  Mantener coherencia enum ↔ names ↔ capacidades ↔ dominio.

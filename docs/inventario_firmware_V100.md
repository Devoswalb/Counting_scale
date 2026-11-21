# Inventario de `firmware_V100`

Revisión en modo solo lectura hecha el 2026-11-21 sobre `main` @ `3725305`
("Dashboard de la pantalla en tres páginas"), con el árbol de trabajo limpio.
Desde `94b4fa4` hay 9 commits nuevos: WiFi y dashboard web, consola telnet, OLED,
contadores por entrada, dashboard de pantalla en tres páginas y cambio de la
tabla de particiones. Es la fase 0 de [estrategia.md](estrategia.md).

---

## 1. Resumen

| Tema | Hallazgo | Consecuencia |
|---|---|---|
| Máscaras de parámetros | **Ya son de 64 bits.** Se usan 33 de 63 posibles. Eventos: 17 de 32. | La advertencia de la sección 7 del documento de inicio ya no aplica. |
| Motores | Se separan bien: 4 archivos propios y 12 puntos de contacto conocidos. | Quitarlos es mecánico (sección 3). |
| Bucle principal | Un solo bucle cooperativo, sin tareas FreeRTOS ni interrupciones. Watchdog de unos 5 s. | **Riesgo para el HX711 a 80 muestras/s** (sección 5). |
| Choque de nombres | Ya existen `modules/counter/`, `DOMAIN_COUNTER` y la palabra `COUNT`. | El módulo de conteo de paquetes necesita **otro nombre**. |
| Pines | El HX711 en GPIO 19/18 y el pedal en el 13 ocupan pines que hoy usan los motores y HOME1. | Quedan libres al quitar los motores. |
| Pruebas | Compilan con MSVC. **No pude ejecutarlas**: la política de Control de aplicaciones de Windows bloqueó el ejecutable en la carpeta temporal. | Hay que ejecutarlas en tu equipo antes de la fase 0. |

## 2. Arquitectura de la base

- **Bucle:** `setup()` llama a `app_init()` y `loop()` llama a `app_run()`. Cada
  vuelta recorre en este orden: E-STOP, entradas (sensores, contadores, motores,
  serie, encoder, pulsador, recetas), `machine_update()`, red y reloj, salidas
  (UI, zumbador, LED, actuadores, consola). Nada debe bloquear.
- **Núcleo:**
  - cola de eventos y FSM con los estados IDLE / RUNNING / FAULT / E-STOP;
  - dominios registrados con `machine_register_domain(DOMAIN_x, ops)`;
  - validación de comandos por la tabla `domain_capabilities.cpp` (rangos por
    parámetro e id);
  - HELP y FACTORY genéricos.
- **Configuración:** `MachineConfig` por secciones, cada una con su clave NVS y
  su versión. Las claves obsoletas se toleran (hay pruebas para ello). Quitar
  una sección no rompe una NVS ya grabada.
- **Pantallas:** LCD 20x4 u OLED 128x64. Se detecta cuál está por su dirección
  I2C. Menú con encoder y dashboard de tres páginas.
- **Red:** WiFi configurable, dashboard web que consume el JSON de
  `status_report`, y consola telnet con contraseña.
- **Particiones:** `min_spiffs`, con dos aplicaciones de 1,875 MB (OTA).

## 3. Dependencias de los motores

**Archivos solo de motores (se pueden quitar enteros):**

- `drivers/stepper/`
- `modules/motor/`
- `domains/domain_motor.*`
- `config/motors.h`
- `test/native/support/fake_stepper.*`
- la librería `FastAccelStepper` en `platformio.ini`

**Puntos de contacto en archivos compartidos:**

| Archivo | Qué hay de motores |
|---|---|
| `app/app_init.cpp`, `app/app_run.cpp` | init, registro del dominio, `motor_update()` |
| `config/machine_config.h/.cpp` | `MotorConfig`, sección `motor`, valores por defecto |
| `modules/persistence/persistence.cpp`, `legacy_config.h` | entrada en la tabla de secciones, importación del formato v5 |
| `core/model/domain_types.h`, `param_types.h`, `names.cpp` | `DOMAIN_MOTOR`; `ACCEL`, `POS`, `MOVE`, `RUN`, `HOME`, `ORIGIN` |
| `core/model/domain_capabilities.cpp` | bloque del dominio MOTOR |
| `domains/domain_factory.cpp`, `core/help/command_help.cpp` | sección y ayuda |
| `input/recipe/recipe_runner.*` | `WAIT MOTOR` |
| `modules/net/status_report.cpp`, `web_dashboard.cpp` | `motors` en el JSON y su tabla web |
| `modules/ui/menu_table.cpp` | submenú Motor 0/1 (con un `static_assert` de 2 motores) |
| `modules/ui/dashboard.cpp` | línea de motores y posiciones |
| `config/sensors.h`, `config/pins.h` | HOME1/HOME2 y pines de motores |
| `test/native/test_base.cpp` | unas 94 menciones (grupo `motor` y recetas con `WAIT MOTOR`) |

## 4. Qué se conserva y qué no

| Bloque | Decisión | Motivo |
|---|---|---|
| Núcleo, lenguaje de comandos, serie, consola, HELP, FACTORY | Se conserva | Base de todo |
| Persistencia, almacenamiento | Se conserva | Parámetros de calibración y certeza |
| Pantallas, menú, dashboard, encoder y su pulsador (`keypad`) | Se conserva | El dashboard hay que rehacerlo para el operario |
| LED, zumbador, E-STOP, watchdog, `system` | Se conserva | Avisos y seguridad |
| Reloj y RTC | Se conserva | Hora en pantalla y en la consola |
| WiFi, telnet, dashboard web | Se conserva | Consola remota y visualización. El historial queda fuera de alcance. |
| Sensores | Se conserva **reducido** | El pedal es una entrada digital con antirrebote. Sobran `LIMIT1`, `SENS2`, `POT1`, `AN2` y HOME. |
| Motores | Se quita | — |
| Recetas | Se quita (propuesta) | No tienen uso en la balanza y dependen de `WAIT MOTOR` |
| Actuadores (relé y PWM) | Se quita (propuesta) | Sin uso previsto. GPIO 5 y 15 son pines de arranque y conviene liberarlos. |
| Contadores por entrada | Se quita (propuesta) | Sin uso, y su nombre choca con el conteo de paquetes |

## 5. Riesgo: lectura del HX711 en el bucle cooperativo

- A 80 muestras/s el HX711 entrega un dato cada **12,5 ms**. Si no se lee a
  tiempo, el siguiente lo sustituye y la muestra se pierde.
- La lectura son 24 pulsos de reloj generados por software. Si la línea SCK
  queda alta más de unos 60 µs, el HX711 se apaga. No conviene que una
  interrupción corte la lectura a mitad.
- El bucle comparte tiempo con la LCD por I2C (actualizar una LCD 20x4 puede
  costar del orden de 10 ms), el servidor web y telnet. **No hay garantía de que
  cada vuelta dure menos de 12,5 ms.**
- **Propuesta:** leer el HX711 en una **tarea FreeRTOS propia**, o con una
  interrupción en el flanco de DOUT, y guardar las muestras en un búfer
  circular que el bucle consume. Sería la primera tarea concurrente de la base,
  así que hay que diseñarla con cuidado (acceso al búfer sin bloqueos).
- **Antes de decidir:** medir la duración máxima de una vuelta del bucle. Medir
  eso es un cambio genérico y útil, y debería hacerse en la base.

## 6. Recomendación: activar o desactivar funciones en la base

Con la opción A (clon con la base como remoto), cada línea borrada aquí en un
archivo compartido puede generar conflictos en cada `merge`. Hay 12 archivos
compartidos con motores, más los de recetas, actuadores y contadores. En vez de
borrar en el clon, propongo:

1. **En `firmware_V100`:** añadir interruptores de compilación por bloque, por
   ejemplo `FEATURE_MOTORS`, `FEATURE_RECIPES`, `FEATURE_OUTPUTS` y
   `FEATURE_COUNTERS` en un `config/features.h`. Con ellos se excluyen el
   registro del dominio, la sección de configuración, el menú, el JSON, la
   ayuda y las pruebas de cada bloque. Es una mejora genérica para la base:
   otras máquinas sin motores también la aprovechan.
2. **En `Counting_scale`:** desactivar esos bloques en `features.h` y en
   `platformio.ini`, cambiar `pins.h` y `sensors.h`, y **añadir** archivos
   nuevos. Así los cambios en archivos compartidos son mínimos.
3. Los valores de los enums (`DOMAIN_MOTOR`, parámetros de motor) pueden
   quedarse aunque no se usen. Quitarlos obliga a tocar tablas de nombres
   compartidas y no aporta nada: el espacio en las máscaras sobra.

El inconveniente es que hay que hacer este trabajo en la base antes del clon,
mientras la sigues modificando. Conviene hacerlo en un momento estable que
elijas tú.

## 7. Nombres para lo nuevo

Ya están ocupados `counter` (módulo y dominio) y la palabra `COUNT`. Propuesta:

- `drivers/hx711/`: driver.
- `modules/scale/`: balanza (tara, calibración, linealidad, estabilidad).
- `lib/weigh_core/`, o similar: núcleo de cálculo en C++ puro (estadística de la
  muestra, modelo de certeza, clasificación de saltos). Va sin Arduino para
  compilarlo en las pruebas nativas.
- Dominios `SCALE` (balanza y calibración) y `SAMPLE` / `PACK`, o un único
  dominio `SCALE` con más parámetros. Hay que decidirlo al diseñar los comandos.

## 8. Pruebas

- `tools/run_native_tests.py` compila tres ejecutables (`test_base`,
  `test_persistence` y `test_console`) con g++, clang++ o MSVC. Los dobles
  (GPIO, serie, NVS, motor y WiFi) están en `test/native/support/`.
- En una copia de `HEAD` hecha en la carpeta temporal, **la compilación terminó
  sin errores con MSVC**. La política de Control de aplicaciones de Windows
  impidió ejecutar el resultado, así que **no está comprobado que pasen**. No se
  intentó saltar esa política.
- Para lo nuevo:
  - un doble del HX711 que reproduzca sesiones grabadas;
  - un cuarto ejecutable para el núcleo de cálculo, que no depende de nada más.

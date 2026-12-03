# Firmware V100: comandos y recetas

Referencia del lenguaje de comandos del dispositivo y del funcionamiento de las
recetas. Vale para la consola serie (115200 baudios), la consola por red
(telnet) y los pasos de una receta.

En el propio dispositivo: `HELP` muestra el resumen y `HELP <DOMINIO>` el
detalle de un dominio, con rangos y ejemplos.

---

## 1. Sintaxis

```
COMANDO DOMINIO id [PARÁMETRO] [valor]
```

- No distingue mayúsculas: `set motor 0 speed 800` = `SET MOTOR 0 SPEED 800`.
- `id` es el número de instancia (motor 0, sensor 3...). Los dominios con una
  sola instancia usan siempre `0`.
- Valores: números enteros (con signo), textos entre comillas (`"Linea A"`,
  hasta 40 caracteres), fechas (`2026-11-19`) y horas (`10:30:00`).
- Hasta 6 palabras por comando; línea de hasta 127 caracteres.
- Un texto termina en la siguiente comilla: no puede contener comillas.

### Comandos

| Comando | Uso |
|---|---|
| `SET` | Cambia un valor o lanza una acción. Se aplica al momento |
| `GET` | Consulta. Sin parámetro, resumen; con parámetro, `DOMINIO id PARÁMETRO=valor` |
| `START` / `STOP` | Arranca o para (la máquina, un motor, una receta...) |
| `SAVE` | Guarda la configuración de ese dominio para que se conserve al reiniciar |
| `RESET` | Rearma la máquina tras FAULT o E-STOP |
| `HELP` | Ayuda |
| `FACTORY` | Restablece la configuración de fábrica |

### Respuestas

| Respuesta | Significado |
|---|---|
| Texto con datos | El comando respondió (`GET`, `SET` con eco...) |
| `OK` | Ejecutado, sin más que decir |
| `[ERR] ...` | Rechazado: valor fuera de rango, uso incorrecto, etc. El mensaje dice el motivo |
| `[ERR] Blocked in FAULT: send RESET` | El estado de la máquina no lo permite |
| `[LOG] ...` / `[DBG] ...` | Mensajes informativos (según el nivel de la consola) |

### SET aplica, SAVE conserva

Lo que se cambia con `SET` se pierde al reiniciar si no se guarda con
`SAVE <DOMINIO> <id>`. Excepciones: `SPLASH` se guarda en cada `SET`, `CUSTOM`
se escribe directamente con `SAVE`, y el reloj lo mantiene el RTC.

---

## 2. Estados de la máquina

| Estado | Qué significa |
|---|---|
| `IDLE` | En reposo. Se aceptan todos los comandos |
| `RUNNING` | Proceso en marcha (`START` o una receta). Se aceptan todos los comandos salvo `FACTORY` |
| `FAULT` | Fallo (configuración, almacenamiento, hardware). Todo detenido |
| `E-STOP` | Parada de emergencia pulsada. Todo detenido |

**En FAULT y E-STOP** solo se aceptan: `GET`, `STOP`, `RESET`, `HELP`,
`FACTORY` y los dominios que no mueven nada: `SENSOR`, `CLOCK`, `CONSOLE`,
`SPLASH`, `RECIPE` (editar; arrancar exige IDLE), `WIFI`, `COUNTER` y el menú.
Lo demás responde `[ERR] Blocked in <estado>: send RESET`.

**Paro seguro**: `STOP`, FAULT y E-STOP detienen en seco todos los motores,
apagan todas las salidas y abortan la receta en curso.

---

## 3. Comandos generales

| Comando | Efecto |
|---|---|
| `GET` | Estado: `STATE=IDLE FAULT=NONE ESTOP=OK DROPPED_EVENTS=0` |
| `START` | IDLE → RUNNING |
| `STOP` | Paro seguro y RUNNING → IDLE |
| `RESET` | FAULT / E-STOP → IDLE. Se rechaza si la seta sigue pulsada |
| `HELP` | Resumen de dominios y comandos |
| `HELP <DOMINIO>` | Parámetros con rangos, ejemplos y cómo guardar |
| `FACTORY` | Toda la configuración a valores de fábrica y reinicio |
| `FACTORY <DOMINIO>` | Solo la de ese dominio y reinicio |

`FACTORY` pide confirmación: hay que repetir el mismo comando antes de 10 s.
No se acepta en RUNNING (enviar `STOP` antes). Dominios con configuración
guardada: `CUSTOM`, `OUT`, `SENSOR`, `MOTOR`, `CONSOLE`, `SPLASH`, `RECIPE`
(las 4 recetas), `WIFI`, `COUNTER`.

---

## 4. Dominios

### MOTOR: motores paso a paso (A4988), id 0..1

| Parámetro | Rango | Efecto |
|---|---|---|
| `SPEED` | 1..50000 pasos/s | Velocidad máxima |
| `ACCEL` | 1..1000000 pasos/s² | Aceleración y frenado |
| `POS` | ±10000000 | Ir a una posición absoluta |
| `MOVE` | ±10000000 | Moverse esa cantidad de pasos (relativo) |
| `RUN` | -1, 0, 1 | Giro continuo en un sentido; `0` para con rampa |
| `HOME` | -1, 1 | Buscar el final de carrera en ese sentido; al encontrarlo, posición = 0 |
| `ORIGIN` | ±10000000 | Fijar la posición actual sin moverse (solo en reposo) |
| `STATE` | solo lectura | 0 IDLE, 1 MOVING, 2 RUNNING, 3 HOMING |

| Comando | Efecto |
|---|---|
| `START MOTOR n` | Giro continuo hacia + (= `RUN 1`) |
| `STOP MOTOR n` | Parar con rampa |
| `GET MOTOR n` | `MOTOR 0 MOTOR1 IDLE POS=0 TARGET=0 SPEED=800 ACCEL=2000 HOMED=0 LIMIT=0 HOME_DIR=-1` |
| `SAVE MOTOR n` | Guarda SPEED, ACCEL y el sentido de HOME |

Notas:
- El homing va como máximo a 1000 pasos/s y recorre como mucho 200000 pasos.
- Las cantidades son pasos del driver: con micropasos (1/8, 1/16) una vuelta
  son más pasos.
- `SET MOTOR ... POS/MOVE/RUN/HOME` responden en cuanto el movimiento empieza,
  no cuando termina (en una receta, usar `WAIT MOTOR`).

```
SET MOTOR 0 SPEED 800
SET MOTOR 0 HOME -1
SET MOTOR 0 POS 1600
SET MOTOR 0 RUN 1
STOP MOTOR 0
```

### SENSOR: entradas, id 0..5

| id | Nombre | Tipo | Pin |
|---|---|---|---|
| 0 | LIMIT1 | Digital | GPIO34 |
| 1 | SENS2 | Digital | GPIO35 |
| 2 | POT1 | Analógica, 0..100 % | GPIO36 (VP) |
| 3 | AN2 | Analógica, 0..3300 mV | GPIO39 (VN) |
| 4 | HOME1 | Digital (final de carrera motor 0) | GPIO13 |
| 5 | HOME2 | Digital (final de carrera motor 1) | GPIO14 |

| Parámetro | Rango | Efecto |
|---|---|---|
| `STATE` | solo lectura | 0/1. En las analógicas: 1 al llegar a HIGH, 0 al bajar a LOW |
| `VALUE` | solo lectura | Valor escalado (analógicas) |
| `COUNT` | 0..1000000 | Activaciones contadas; `SET ... COUNT 0` lo pone a cero |
| `LOW` / `HIGH` | ±1000000 | Umbrales de las analógicas (LOW ≤ HIGH) |

| Comando | Efecto |
|---|---|
| `GET SENSOR n` | Resumen |
| `START SENSOR n` | Informa por la consola de cada cambio |
| `STOP SENSOR n` | Deja de informar |
| `SAVE SENSOR n` | Guarda LOW y HIGH (solo analógicas) |

### OUT: salidas, id 0..1

| id | Nombre | Tipo | Pin |
|---|---|---|---|
| 0 | RELAY1 | Digital (relé activo en bajo) | GPIO5 |
| 1 | PWM1 | PWM a 1 kHz | GPIO15 |

| Parámetro | Rango | Efecto |
|---|---|---|
| `STATE` | 0, 1 | Apagar / encender |
| `PULSE` | 1..60000 ms | Pulso de esa duración (digital) |
| `TIME` | 0..60000 ms | Periodo del parpadeo (digital) |
| `DUTY` | 0..100 % | Digital: % encendido del parpadeo. PWM: nivel |

| Comando | Efecto |
|---|---|
| `START OUT n` | Digital: parpadeo con TIME y DUTY. PWM: aplica el nivel |
| `STOP OUT n` | Apagar |
| `GET OUT n` | `OUT 0 RELAY1 DIGITAL STATE=0 TIME=500 DUTY=50` |
| `SAVE OUT n` | Guarda TIME y DUTY |

### COUNTER: contadores asignables, id 0..3

Cuentan las activaciones de una entrada desde que se asignan o se borran. La
cuenta no se guarda: vuelve a 0 al reiniciar.

| Parámetro | Rango | Efecto |
|---|---|---|
| `INPUT` | -1..5 | Sensor que cuenta (-1 = ninguno). Asignar pone la cuenta a 0 |
| `VALUE` | 0..1000000 | Cuenta; `SET ... VALUE 0` la borra |
| `STATE` | solo lectura | 1 contando, 0 en pausa |

| Comando | Efecto |
|---|---|
| `START COUNTER n` / `STOP COUNTER n` | Reanudar / pausar |
| `GET COUNTER n` | Entrada, cuenta y estado |
| `SAVE COUNTER n` | Guarda la entrada asignada (no la cuenta) |

El dashboard de la pantalla muestra el primer contador asignado y su ritmo en
unidades por minuto.

### CLOCK: reloj, id 0

| Comando | Efecto |
|---|---|
| `GET CLOCK 0` | Fecha y hora, y su origen: `RTC`, o `MANUAL` si se ajustó sin RTC |
| `SET CLOCK 0 "2026-11-19 10:30"` | Fecha y hora |
| `SET CLOCK 0 2026-11-19` | Solo la fecha |
| `SET CLOCK 0 10:30:00` | Solo la hora |
| `SET CLOCK 0 HOUR 10` | Un campo: `YEAR` (2000..2099), `MONTH`, `DAY`, `HOUR`, `MINUTE`, `SECOND` |

Sin `SAVE`: el RTC conserva la hora. Sin RTC, la hora ajustada se pierde al reiniciar.

### WIFI: red y dashboard web, id 0

| Parámetro | Rango | Efecto |
|---|---|---|
| `SSID` | texto, 1..32 | Nombre de la red |
| `PASS` | texto, 8..40 (`""` = red abierta) | Clave |
| `STATE` | solo lectura | 0 OFF, 1 CONNECTING, 2 CONNECTED, 3 RETRY |

| Comando | Efecto |
|---|---|
| `START WIFI 0` | Conectar y marcar la conexión al arrancar |
| `STOP WIFI 0` | Desconectar y desmarcar la conexión al arrancar |
| `GET WIFI 0` | Estado, IP, señal, MAC, dirección del dashboard y de telnet |
| `SAVE WIFI 0` | Guarda SSID, PASS y si conecta al arrancar |

Con conexión: dashboard en `http://<IP>/`, esta guía en `http://<IP>/help`
(enlace "Comandos" del dashboard) y estado en JSON en
`http://<IP>/api/status` (todo de solo lectura). Si la red no aparece o se pierde, se
reintenta cada 10 s; la máquina funciona igual con o sin red.

```
SET WIFI 0 SSID "Planta"
SET WIFI 0 PASS "clave1234"
START WIFI 0
SAVE WIFI 0
```

### CONSOLE: consola, id 0

| Parámetro | Rango | Efecto |
|---|---|---|
| `LEVEL` | 0..3 | 0 SILENT, 1 QUIET (solo errores), 2 LOG (por defecto), 3 DEBUG |
| `PASS` | texto, 8..32 sin espacios (`""` = desactivar) | Contraseña de la consola por red |

| Comando | Efecto |
|---|---|
| `GET CONSOLE 0` | Nivel y si la consola por red está activada |
| `SAVE CONSOLE 0` | Guarda LEVEL y PASS |

**Consola por red (telnet)**: puerto 23, con WiFi conectada y contraseña
configurada. Una sesión a la vez; 3 intentos de contraseña; 60 s para
escribirla; se cierra tras 15 min sin actividad. La contraseña viaja sin
cifrar: usar solo en una red de confianza.

### SPLASH: pantalla inicial, id 0

| Parámetro | Rango | Efecto |
|---|---|---|
| `LINE1` / `LINE2` | texto, 0..20 | Líneas de la pantalla de arranque |
| `TIME` | 0..10000 ms | Duración (0 = sin pantalla inicial) |

`GET SPLASH 0` la muestra. Cada `SET` se guarda al momento.

### CUSTOM: textos libres, id 0..9

| Comando | Efecto |
|---|---|
| `SAVE CUSTOM n "texto"` | Guarda el texto (hasta 16 caracteres) |
| `GET CUSTOM n` | Lo muestra |

### RECIPE: recetas, id 0..3

Ver la sección siguiente.

---

## 5. Recetas

Una receta es una secuencia de pasos que el dispositivo ejecuta como si se
escribieran por la consola, uno tras otro, con esperas entre ellos.

- 4 recetas (0..3), de hasta 24 pasos cada una.
- Cada paso es un texto de hasta 40 caracteres.
- `CYCLES`: cuántas veces se repite la receta completa (0 = sin fin; por
  defecto 1).

### 5.1 Tipos de paso

| Paso | Efecto |
|---|---|
| Un comando | Cualquier comando de dominio: `SET OUT 0 STATE 1`, `SET MOTOR 0 MOVE 200`... |
| `WAIT <ms>` | Pausa de 0..3600000 ms (1 hora) |
| `WAIT SENSOR <id> <0\|1>` | Espera a que el sensor tenga ese estado |
| `WAIT MOTOR <id>` | Espera a que el motor termine (estado IDLE) |

No se admiten como paso: los comandos generales (`START`, `STOP`, `RESET`,
`GET` sin dominio), los del dominio `RECIPE`, `HELP` y `FACTORY`.

### 5.2 Edición (por consola)

| Comando | Efecto |
|---|---|
| `SET RECIPE n ADD "paso"` | Añade un paso al final |
| `SET RECIPE n STEP i "paso"` | Sustituye el paso i (1..24) |
| `SET RECIPE n INSERT i "paso"` | Inserta en la posición i y desplaza los siguientes |
| `SET RECIPE n DELETE i` | Borra el paso i (`DELETE 0` = borrar todos) |
| `SET RECIPE n CYCLES c` | Ciclos (0..65535; 0 = sin fin) |
| `GET RECIPE n` | Lista los pasos, los ciclos y si está en marcha o sin guardar |
| `SAVE RECIPE n` | Guarda la receta |

- Cada paso se valida al escribirlo, igual que en la consola: un paso mal
  escrito se rechaza con el motivo y no se añade.
- `GET RECIPE n` muestra `UNSAVED` si hay cambios sin guardar. Una receta sin
  guardar se puede ejecutar, pero se pierde al reiniciar.
- La receta en marcha no se puede editar (pararla antes).

### 5.3 Ejecución

| Comando | Efecto |
|---|---|
| `START RECIPE n` | Arranca la receta. Exige IDLE: la máquina pasa a RUNNING |
| `STOP RECIPE n` | La para con paro seguro |
| `GET RECIPE n STATE` | 1 si está en marcha |
| `GET RECIPE n STEP` | Paso en curso (1..n; 0 si no está en marcha) |

También desde el menú de la pantalla: **Recipes → Start recipe 0..3** y
**Stop all**. Las recetas se editan solo por consola.

Cómo avanza:
1. Ejecuta un paso por vuelta del programa principal.
2. Un **comando** pasa al siguiente paso cuando la máquina lo da por ejecutado.
   Los movimientos de motor se dan por ejecutados al empezar: para esperar a
   que terminen, añadir `WAIT MOTOR`.
3. Un **WAIT** retiene la receta hasta que se cumple.
4. Al terminar el último paso empieza el ciclo siguiente; tras el último ciclo
   la máquina vuelve a IDLE **sin tocar las salidas**: quedan como las dejó la
   receta.

Una sola receta a la vez. El progreso se ve en la consola (`[LOG] RECIPE 0
started`, `done`...), en `GET RECIPE n`, en el dashboard de la pantalla
(`R0 5/12 c2/10`: receta, paso/total, ciclo/total) y en el dashboard web.

### 5.4 Cuándo se detiene

| Causa | Qué pasa |
|---|---|
| Termina los ciclos | Vuelve a IDLE; salidas como estén |
| `STOP RECIPE n` o `STOP` | Paro seguro (motores parados, salidas apagadas) y IDLE |
| E-STOP o FAULT | Paro seguro; la receta se aborta |
| Un paso falla (rechazado o bloqueado) | Paro seguro: `[ERR] RECIPE 0 aborted at step 3: command failed` |
| La máquina sale de RUNNING por otro motivo | La receta se detiene |

### 5.5 Precauciones

- **Los WAIT no tienen tiempo máximo.** Si el sensor nunca cambia o el motor
  no termina, la receta queda esperando hasta que se pare con `STOP`.
- **La consola sigue activa durante la receta**: un comando escrito a mano se
  ejecuta en medio de ella.
- **Un paso no puede llevar comillas**: no caben comandos con texto
  (`SET WIFI 0 SSID "..."`, `SET SPLASH 0 LINE1 "..."`).
- **Evitar `SAVE` dentro de una receta que se repite**: cada `SAVE` escribe en
  la memoria flash, que tiene vida limitada.
- No hay saltos, condiciones ni variables: la receta es lineal.

### 5.6 Ejemplos

**Banda transportadora: avanzar hasta detectar un producto, marcarlo y seguir
(sin fin)**

```
SET RECIPE 0 DELETE 0
SET RECIPE 0 ADD "SET MOTOR 0 SPEED 800"
SET RECIPE 0 ADD "SET MOTOR 0 RUN 1"
SET RECIPE 0 ADD "WAIT SENSOR 1 1"
SET RECIPE 0 ADD "SET MOTOR 0 RUN 0"
SET RECIPE 0 ADD "WAIT MOTOR 0"
SET RECIPE 0 ADD "SET OUT 0 PULSE 200"
SET RECIPE 0 ADD "WAIT 500"
SET RECIPE 0 CYCLES 0
SAVE RECIPE 0
START RECIPE 0
```

Con `SET COUNTER 0 INPUT 1` el contador lleva la cuenta de productos.

**Posicionado con referencia: buscar el origen, ir a una posición, activar la
salida 1 s y volver (10 veces)**

```
SET RECIPE 1 DELETE 0
SET RECIPE 1 ADD "SET MOTOR 0 HOME -1"
SET RECIPE 1 ADD "WAIT MOTOR 0"
SET RECIPE 1 ADD "SET MOTOR 0 POS 1600"
SET RECIPE 1 ADD "WAIT MOTOR 0"
SET RECIPE 1 ADD "SET OUT 0 STATE 1"
SET RECIPE 1 ADD "WAIT 1000"
SET RECIPE 1 ADD "SET OUT 0 STATE 0"
SET RECIPE 1 ADD "SET MOTOR 0 POS 0"
SET RECIPE 1 ADD "WAIT MOTOR 0"
SET RECIPE 1 CYCLES 10
SAVE RECIPE 1
```

Para corregir un paso: `GET RECIPE 1` muestra los números y
`SET RECIPE 1 STEP 3 "SET MOTOR 0 POS 2000"` lo sustituye.

---

## 6. Límites

| Elemento | Límite |
|---|---|
| Motores | 2 (id 0..1) |
| Sensores | 6 (id 0..5) |
| Salidas | 2 (id 0..1) |
| Contadores | 4 (id 0..3), hasta 1000000 |
| Recetas | 4 × 24 pasos de 40 caracteres |
| Textos en comandos | 40 caracteres |
| Textos CUSTOM | 10 de 16 caracteres |
| Pantalla inicial | 2 líneas de 20 caracteres, hasta 10 s |
| Clave WiFi | 8..40 caracteres o red abierta |
| Contraseña telnet | 8..32 caracteres sin espacios |

Las tablas de motores, sensores y salidas están en `src/config/` (motors.h,
sensors.h, actuators.h): cambiar el hardware de un proyecto es editar esas
tablas.

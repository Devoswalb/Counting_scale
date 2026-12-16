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

- No distingue mayúsculas: `set out 0 duty 50` = `SET OUT 0 DUTY 50`.
- `id` es el número de instancia (salida 0, sensor 3...). Los dominios con una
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
| `START` / `STOP` | Arranca o para (la máquina, una salida, una receta...) |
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
`SPLASH`, `RECIPE` (editar; arrancar exige IDLE), `WIFI`, `COUNTER`, `SCALE`,
`SAMPLE`, `PACK`, `BULK`, `LOG` y el menú.
Lo demás responde `[ERR] Blocked in <estado>: send RESET`.

**Paro seguro**: `STOP`, FAULT y E-STOP apagan todas las salidas y abortan la
receta en curso.

**En la pantalla**, el encoder recorre cinco páginas: **BALANZA**, **GRANEL**,
**CONTEO**, **AJUSTES** y **APAGAR** (un giro a la izquierda desde BALANZA). La pulsación larga abre el menú desde cualquiera; el
menú raíz es Rearmar, Balanza, Granel, Conteo y Ajustes.

La página **AJUSTES** muestra la hora arriba a la derecha (vacía con el reloj
sin ajustar) y la red: `IP 192.168.1.40` y debajo la señal y el telnet
(`Senal -62dBm  Tel:si`); sin conexión, `WiFi apagada` / `WiFi conectando` y
el tiempo encendido (`Activo 3h12m`). Sus funciones abren los submenús de
**Ajustes**:

| Función | Submenú |
|---|---|
| **Reloj** | Year, Month, Day, Hour, Minute, Second |
| **Sleep** | Apagar tras (min sin uso; 0 = no). Abre ya editando el valor |
| **WiFi** | Redes disponibles de mejor a peor señal (ver `WIFI`) |

**Equipo** (Parar todo, Rearmar y E/S: Salidas, Sensores, Recetas y
Contadores) queda en el menú: pulsación larga → Ajustes → Equipo, y como
función de la página con FAULT o E-STOP.

Con **FAULT o E-STOP** la pantalla salta a AJUSTES: el motivo (`Fallo: HW` /
`Parada emergencia`), qué hacer, y las funciones **Rearmar** (ya marcada: un
pulso envía `RESET`) y **Equipo**.

### Apagado (POWER)

| Comando | Qué hace |
|---|---|
| `STOP POWER 0` | Apaga el equipo. Se rechaza con un conteo de paquetes abierto o su lote sin responder |
| `SET POWER 0 TIME 15` | Apagado automático tras 15 min sin uso (0 = desactivado, máx. 240). Se guarda al momento |
| `GET POWER 0` | `POWER TIME=15 IDLE=42`: minutos del apagado automático y segundos sin uso |

Con un conteo de paquetes abierto (o la pregunta del lote sin responder) el
equipo no se apaga: la página APAGAR muestra `Conteo en curso / Termine con
Fin` con la función **Ir a conteo**, y el apagado automático espera.

**Apagar:** en la página **APAGAR** (símbolo de encendido en grande), **dos
pulsos**: el primero marca Apagar (el símbolo se invierte) y el segundo apaga.
Para no apagar: girar a Cancelar, pulsación larga o 10 s sin tocar. Si hay un
muestreo, conteo o granel en curso, la página dice qué se pierde. El tiempo del
apagado automático se ajusta en **AJUSTES → Sleep**. El equipo para todo (las sesiones abiertas quedan
como abandonadas en el registro de campo), muestra `Apagando...`, toca la
quinta bajando, corta los 3,3 V de los periféricos (EN del U1V11A, GPIO 27) y
duerme el ESP32. Sin carga, el powerbank se apaga solo.

**Encender:** pulsar el encoder. El pulsador pone 1k sobre la salida del
powerbank y lo despierta; si el powerbank no se había apagado, despierta al
ESP32. El equipo arranca desde cero (la muestra no se conserva).

**Sin uso** (sin teclas, comandos ni cambios de peso de más de 2 g) durante el
tiempo configurado, se apaga solo. Los últimos 30 s la pantalla lo avisa
(`APAGADO AUTOMATICO`, `en 25 s`); cualquier tecla lo cancela. El `STOP`
global no apaga.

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
guardada: `CUSTOM`, `OUT`, `SENSOR`, `CONSOLE`, `SPLASH`, `RECIPE`
(las 4 recetas), `WIFI`, `COUNTER`, `SAMPLE`, `SCALE`, `PACK`, `BULK`.

---

## 4. Dominios

### SENSOR: entradas, id 0..3

| id | Nombre | Tipo | Pin |
|---|---|---|---|
| 0 | LIMIT1 | Digital | GPIO34 |
| 1 | SENS2 | Digital | GPIO35 |
| 2 | POT1 | Analógica, 0..100 % | GPIO36 (VP) |
| 3 | AN2 | Analógica, 0..3300 mV | GPIO39 (VN) |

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
| `INPUT` | -1..3 | Sensor que cuenta (-1 = ninguno). Asignar pone la cuenta a 0 |
| `VALUE` | 0..1000000 | Cuenta; `SET ... VALUE 0` la borra |
| `STATE` | solo lectura | 1 contando, 0 en pausa |

| Comando | Efecto |
|---|---|
| `START COUNTER n` / `STOP COUNTER n` | Reanudar / pausar |
| `GET COUNTER n` | Entrada, cuenta y estado |
| `SAVE COUNTER n` | Guarda la entrada asignada (no la cuenta) |

El dashboard de la pantalla muestra el primer contador asignado y su ritmo en
unidades por minuto.

### SCALE: balanza, id 0

Peso neto (tras la tara) y si la lectura está estable: variación de menos de
0,3 g durante 300 ms (con el HX711 a 80 lecturas/s) o unos 400 ms (a 10/s).

Al arrancar busca el HX711 (DOUT en GPIO 19, SCK en GPIO 18) durante 1,5 s. Si
no responde, usa un **simulador** con ruido y oscilación al poner peso, y lo
avisa por consola. Después mide el ritmo de lectura y toma como cero la
primera lectura estable (si está a menos de 200 g del cero calibrado).

| Parámetro | Rango | Efecto |
|---|---|---|
| `TARE` | 1 | Pone el peso actual a cero (bandeja o bolsa vacía) |
| `CAL` | 50..2000 g | Calibra con una masa conocida (ver abajo) |
| `FACTOR` | ±50000000 | Factor en cuentas del ADC por kg; para restaurar uno conocido |
| `ADD` | ±3000000 mg | Solo simulador: añade (o quita) peso a la bandeja |
| `VALUE` | solo lectura | Peso neto en mg |
| `STATE` | solo lectura | 1 estable, 0 en movimiento o con fallo |
| `RAW` | solo lectura | Lectura del ADC en cuentas |

| Comando | Efecto |
|---|---|
| `GET SCALE 0` | `SCALE 0 12.03 g STABLE HX711` y, debajo, `RAW`, `FACTOR` y `RATE` |
| `SET SCALE 0 TARE 1` | Tara |
| `SET SCALE 0 CAL 200` | Calibra con la pesa de 200 g |
| `SAVE SCALE 0` | Guarda la calibración (factor y cero) |
| `SET SCALE 0 ADD 12000` | Simulador: pone una pieza de 12 g |

`GET SCALE 0` añade `UNCALIBRATED` mientras no se haya calibrado, `NO_DATA`
si el HX711 deja de responder durante 1 s, `SATURATED` si el ADC llega a un
extremo (célula sobrecargada o mal conectada) y `WIRING` si la señal está mal
cableada: tras cada lectura un HX711 sube DOUT, y si DOUT sigue en bajo (DOUT
unido a SCK o a GND, mal contacto en la protoboard) lo leído no vale. Sin ese
control se vería un peso fijo con el ADC en -1 o 0 y miles de lecturas por
segundo. Con `NO_DATA` o `WIRING`, `RAW` sale como `----`. Con un fallo no
hay lecturas estables y la página BALANZA lo indica; se recupera solo.

**En la pantalla**, la primera página del dashboard es **BALANZA**: el peso
neto en grande con dos decimales (`2000.00 g`) y el estado (`ESTABLE`, `SIM`, `SOBRECARGA`,
`FALLO`). Con `ESTABLE` se muestra la media de la meseta y queda fija hasta
que el peso se mueve. Abajo están sus funciones, **Tara** y **Ajustes**: pulsar entra a
elegir, girar mueve la marca y el siguiente pulso activa la elegida
(pulsación larga, o 10 s sin tocar, cancela). **Ajustes** abre el submenú
**Balanza** del menú; "< Back" vuelve al dashboard. Girar fuera de la
elección cambia de página; la pulsación larga abre el menú desde cualquier
página.

**En Wokwi** el diagrama lleva un `wokwi-hx711` con célula de 5 kg (GPIO 19 y
18), así que el equipo lo detecta y el simulador (`ADD`) queda desactivado. El
peso se cambia con el deslizador de la célula (clic sobre ella durante la
simulación). Esa célula da solo 0..2100 cuentas para 0..5 kg: unos 2,4 g por
cuenta, demasiado poco para `CAL` (exige al menos 50 cuentas por gramo).
Fijar el factor a mano:

```
SET SCALE 0 FACTOR 420
SAVE SCALE 0
```

Con 2,4 g de resolución sirve para ver la balanza, el menú y las pantallas,
pero no para probar el conteo de piezas pequeñas (etiquetas, muestreo fino).
Para eso, quitar la pieza `cell1` del diagrama: sin HX711, el equipo usa el
simulador, con resolución de miligramos.

**Calibración** (menú **Balanza** o consola):

1. Bandeja vacía y estable: `SET SCALE 0 TARE 1`.
2. Poner la masa conocida y esperar a que se estabilice.
3. `SET SCALE 0 CAL <gramos>`: el peso pasa a leer esa masa. Si la célula está
   conectada al revés, el factor sale negativo y se lee bien igualmente.
4. `SAVE SCALE 0` para conservarla tras reiniciar.

Se rechaza si la lectura no es estable, si apenas cambió con la masa o si el
factor resultante es absurdo (célula mal conectada).

### SAMPLE: muestreo pieza a pieza, id 0

Mide el peso unitario poniendo las piezas de una en una sobre la bandeja; cada
lectura estable nueva cuenta como una pieza (pitido corto). Quitar la última
pieza la descuenta; vaciar la bandeja no borra la muestra. Hacen falta 20
piezas para terminar. Con cada pieza se recalculan la media, el CV, la certeza
de que un paquete del objetivo se cuente bien y la cantidad máxima viable
(la mayor que se cuenta bien con los riesgos fijados).

Si una pieza pesa como dos, o se sale del rango de las anteriores, el equipo
pregunta: en la página CONTEO aparece con **Descartar** ya marcada (un pulso
descarta; girar a **Contar** y pulsar la cuenta); por consola,
`SET SAMPLE 0 ACCEPT 0|1`. Si las primeras piezas no son coherentes entre sí,
hay que empezar de nuevo.

| Parámetro | Rango | Efecto |
|---|---|---|
| `TARGET` | 1..2000 | Cantidad objetivo del paquete |
| `RSHORT` | 1..500000 ppm | riesgo_corto: probabilidad máxima de dar por bueno un paquete con menos piezas (1000 = 1/1000) |
| `ROVER` | 1..1000000 ppm | riesgo_regalo: probabilidad máxima de que sobren piezas (50000 = 5 %) |
| `BAGSD` | 0..5000 cg | Variación (desviación típica) del peso de las bolsas, en centésimas de gramo |
| `LOW` | 10..95 % | Salto mínimo para contar una pieza, en % de la mediana (50) |
| `HIGH` | 105..300 % | Salto máximo para contar una pieza (150); por encima se pregunta |
| `DOUBLE` | 110..500 % | Hasta aquí se pregunta "¿doble?" (250); más, "fuera de rango" |
| `ACCEPT` | 0..1 | Respuesta a la pregunta: 1 contar, 0 descartar |
| `STATE` | solo lectura | 0 sin muestra, 1 esperando el cero, 2 en curso, 3 pregunta pendiente, 4 terminado |
| `COUNT` | solo lectura | Piezas en la muestra |

| Comando | Efecto |
|---|---|
| `START SAMPLE 0` | Empieza un muestreo (descarta el anterior). Toma como cero la bandeja vacía |
| `STOP SAMPLE 0` | Termina el muestreo (mínimo 20 piezas y sin pregunta pendiente) |
| `GET SAMPLE 0` | Estado, piezas, media, desviación, CV, certeza y cantidad máxima viable |
| `SAVE SAMPLE 0` | Guarda `TARGET`, `RSHORT`, `ROVER`, `BAGSD`, `LOW`, `HIGH` y `DOUBLE` (no la muestra) |

Cambiar el objetivo, los riesgos o la variación de las bolsas recalcula la
certeza sin repetir la muestra. Los márgenes deben cumplir
`LOW < 100 < HIGH < DOUBLE` y valen para las piezas siguientes.

**En la pantalla**, el muestreo y el conteo de paquetes son la página
**CONTEO** del dashboard (la tercera); sus funciones cambian con la etapa y
el dashboard salta a ella al cambiar de etapa:

| Etapa | Número grande | Funciones |
|---|---|---|
| Sin muestra | `----` | **Muestrear**, **Ajustes** |
| Muestreo | piezas de la muestra; arriba la certeza; debajo el CV (desde la 2.ª pieza) y `Faltan 12` o `Max 800` | **Terminar** (avisa si faltan piezas), **Cancelar** |
| Pregunta | piezas; arriba `Doble? 1.03 g` | **Descartar** (ya marcada), **Contar** |
| Muestreo terminado | el objetivo; arriba la certeza | **Iniciar** (el conteo), **Muestrear** |
| Bolsa | peso en g | **Tarar**, **Terminar** |
| Sin paquete | paquetes cerrados | **Tarar**, **Fin**, **Ajustes** |
| Paquete | cantidad; arriba el veredicto | **Terminar**, **Ajustes** |
| Verificar | piezas contadas a mano | **Listo**, **Cambiar** |
| Guardar lote | número de lote (4 cifras); debajo `42 paq prom 152.30 g`; arriba `Repetido` o `Sin hora` si toca | **Guardar** (ya marcada), **Cambiar**, **No** |

**Ajustes** abre el submenú **Conteo**: objetivo, riesgos, variación de la
bolsa, verificación (`VERIFY`, `VBOOST`, `VSPAN`) y márgenes del muestreo;
**Guardar ajustes** guarda todo. En la etapa Muestreo terminado se llega con
la pulsación larga (menú general > Conteo).

### PACK: conteo de paquetes, id 0

Cuenta cada paquete por su peso con el modelo del **último muestreo
terminado**: su objetivo y sus riesgos (`SET SAMPLE 0 TARGET ...`, también si
se cambian durante el conteo). Sin pedal: cada lectura estable se evalúa sola.

1. Con el muestreo terminado, **Iniciar** en la página CONTEO (`START PACK 0`).
2. Bolsa vacía en la bandeja y **Tarar** (`SET PACK 0 TARE 1`).
3. Poner el paquete lleno. La página muestra arriba el resultado, en grande la
   cantidad, y suena una señal:

| Resultado | Pantalla | Señal |
|---|---|---|
| Conforme | `CONFORME` | dos pitidos agudos |
| Faltan / sobran | `FALTAN 2` / `SOBRAN 1` | un pitido grave largo |
| Dudoso | `Certeza 87.3%` (cantidad probable, pero se supera un riesgo: cuánto fiarse) | tres pitidos |
| No válido | `NO VALIDO` (fuera de capacidad o sin modelo) | un pitido muy grave |

4. Corregir **con el paquete en la balanza**: cada lectura estable que cambia
   media pieza o más es una nueva pesada del mismo paquete.
5. Retirar el paquete: queda cerrado. Si toca verificarlo (al azar, 1 de cada
   `VERIFY`), la página pide **contarlo a mano**. El número parte del
   calculado: si coincide, **Listo**; si no, **Cambiar**, girar hasta lo
   contado, pulsar y **Listo** (`SET PACK 0 KREAL <n>`). Si no coincide con
   el calculado, suena una alarma y durante `VSPAN` paquetes se verifica 1 de
   cada `VBOOST`.

**Terminar** (o **Fin**) para el conteo. Un muestreo nuevo para el conteo.

**Lote.** Al parar un conteo con al menos un paquete, la página pregunta si
se guarda el resumen como lote (tabla `lotes.csv`, `LOG 3`). El número
propuesto es el último guardado + 1; **Cambiar** lo ajusta con el encoder
(girar rápido avanza de 100 en 100). Se admite repetir un número (avisa
`Repetido`). Sin reloj ajustado se guarda sin fechas (`Sin hora`). Mientras
no se responda, el conteo sigue abierto: no se puede empezar otro ni apagar.
Desde la consola: `SET PACK 0 LOT <n>` guarda con ese número, `SET PACK 0 LOT
-1` no guarda. Un conteo sin paquetes no pregunta.

| Parámetro | Rango | Efecto |
|---|---|---|
| `TARE` | 1 | Tara con la bolsa vacía (sin paquete en la bandeja) |
| `KREAL` | 0..2000 | Piezas contadas a mano del paquete que se verifica |
| `LOT` | -1..9999 | Responde a la pregunta del lote: guardarlo con ese número, o -1 para no guardarlo. `GET PACK 0 LOT`: el número propuesto (-1 sin pregunta) |
| `VERIFY` | 0..10000 | Verificar 1 de cada N paquetes (0 = nunca; 100 de fábrica) |
| `VBOOST` | 1..1000 | Tras un fallo, 1 de cada N (5) |
| `VSPAN` | 0..10000 | Paquetes con la verificación reforzada (50) |
| `STATE` | solo lectura | 0 parado, 1 esperando bolsa, 2 sin paquete, 3 paquete en la bandeja, 4 verificando |
| `COUNT` | solo lectura | Paquetes cerrados |

| Comando | Efecto |
|---|---|
| `START PACK 0` / `STOP PACK 0` | Empezar / terminar (con resumen) |
| `GET PACK 0` | Estado, última pesada (cantidad, veredicto, probabilidades) y resumen |
| `SAVE PACK 0` | Guarda `VERIFY`, `VBOOST` y `VSPAN` |

Cada pesada queda en la tabla de paquetes del registro de campo (`LOG 2`),
con el conteo manual cuando se verificó.

### BULK: conteo a granel, id 0

Para piezas **pequeñas y uniformes** (etiquetas sueltas), sin muestreo pieza a
pieza: el operario pone una muestra contada a mano **toda a la vez** y después
montones grandes. El resultado es una **estimación con margen** al 95 %
(`~5000 +-15 pz`); solo es exacta mientras el margen es 0.

En la pantalla es la página **GRANEL** del dashboard (la segunda); sus
funciones cambian con la etapa y se usan como en BALANZA (pulsar, girar para
elegir, pulsar para activar). Al cambiar de etapa el dashboard salta a ella.

1. **Iniciar** (`START BULK 0`). No empieza durante un muestreo. Detenida,
   la página muestra las piezas de la muestra y, si hay, el objetivo.
2. Bandeja vacía (el peso en grande debe quedar en cero) y **Tarar**
   (`SET BULK 0 TARE 1`).
3. Poner las piezas de la muestra (30 de fábrica) y **Listo** toma la
   muestra con el número que se ve (`SET BULK 0 PIECES 30`). Si se pusieron
   otras, **Cambiar**: el número se pone en negativo, girar hasta las piezas
   puestas y pulsar para confirmarlo; queda marcada **Listo** y otro pulso
   toma la muestra. La pulsación larga cancela y deja el número anterior.
   Hace falta una lectura estable. **Fin** termina el granel.
4. **Ampliar la muestra** (opcional): añadir piezas poco a poco, sin pasar de
   lo que indica `Hasta N pz`. Cada lectura cuya cantidad es segura al
   99 % pasa a ser la nueva muestra (un pitido corto) y el error de la pieza
   baja. Si la línea muestra `Pieza x g`, la muestra ya no puede crecer: las
   piezas no son lo bastante uniformes o la balanza no da más resolución.
5. Poner el montón. Margen 0: conteo exacto, `480 pz` con `EXACTO 99.9%`
   arriba. Margen mayor: estimación, `~5000 pz` con `ESTIMADO` arriba y el
   margen (`+-15 pz`) en la línea de detalle.
6. **Terminar** (`STOP BULK 0`) deja el resumen y vuelve a la etapa 1.
   **Ajustes** abre el submenú **Granel** (muestra, objetivo, CV, ruido).

El objetivo es 0 de fábrica (sin objetivo). Con `TARGET` > 0 la línea de
detalle dice cuántas faltan (`Faltan 240`), cuántas añadir para asegurarlo
(`Asegurar +12`) y avisa con dos pitidos agudos cuando la cantidad menos el
margen llega al objetivo (`OBJETIVO OK`). Se puede cambiar en cualquier
etapa; solo se conserva tras reiniciar si se guarda (**Guardar ajustes**).

El margen depende del CV de las piezas, que no se mide (las piezas no se pesan
de una en una): `CV` es un valor supuesto y conviene que sea **conservador**.
Con un CV menor que el real, el margen sale corto y la ampliación de la muestra
puede equivocarse.

| Parámetro | Rango | Efecto |
|---|---|---|
| `TARE` | 1 | Tara con la bandeja vacía, al empezar |
| `PIECES` | 1..1000 | Piezas de la muestra; esperando la muestra, la toma (30) |
| `TARGET` | 0..100000 | Cantidad objetivo (0 = sin objetivo) |
| `CV` | 1..200 | CV supuesto de las piezas, en décimas de % (20 = 2 %) |
| `NOISE` | 1..1000 | Ruido de una lectura estable de la balanza, en mg (20) |
| `STATE` | solo lectura | 0 parado, 1 esperando tara, 2 esperando la muestra, 3 contando |
| `VALUE` | solo lectura | Cantidad estimada (0 sin estimación) |
| `COUNT` | solo lectura | Piezas de la muestra vigente |

| Comando | Efecto |
|---|---|
| `START BULK 0` / `STOP BULK 0` | Empezar / terminar |
| `GET BULK 0` | Estimación, margen, muestra (pieza y su error) y ajustes |
| `SAVE BULK 0` | Guarda `PIECES`, `CV`, `NOISE` y `TARGET` |

El granel no se guarda en el registro de campo.

### LOG: registro de campo, id 0..3

Cada muestreo queda registrado en la flash (LittleFS) para analizar después el
método con datos reales. Hay cuatro tablas: **0** sesiones (una fila por muestreo,
al terminarlo o abandonarlo), **1** piezas (una fila por cada salto, incluidos
los descartados y las retiradas), **2** paquetes (una fila por pesada del
conteo de paquetes, con el conteo manual si se verificó) y **3** lotes (el
resumen de cada conteo de paquetes que se guardó: lote, sesión, inicio, fin,
duración, paquetes por hora, cierre normal o interrumpido, paquetes, objetivo,
piezas, peso medio/mínimo/máximo, conformes, corregidos, dudosos, verificados,
fallos de verificación y la muestra: piezas, peso unitario y CV). Pesos y
piezas salen de la última pesada de cada paquete; las piezas de un paquete
verificado son las contadas a mano.

Se descargan como CSV desde el dashboard web, sección **Datos de campo**, o
directamente en `http://<IP>/datos/sesiones.csv`, `/datos/piezas.csv` y
`/datos/paquetes.csv` y `/datos/lotes.csv`. El botón **Borrar las tablas** pide la contraseña de la
consola por red (`SET CONSOLE 0 PASS`); sin contraseña configurada no se puede
borrar desde la web. Tres intentos fallidos lo bloquean un minuto.

| Parámetro | Rango | Efecto |
|---|---|---|
| `DELETE` | 1 | Borra la tabla (descargarla antes) |
| `COUNT` | solo lectura | Filas |
| `VALUE` | solo lectura | % de la capacidad usado |
| `STATE` | solo lectura | 1 si la próxima rotación borrará las filas más antiguas |

| Comando | Efecto |
|---|---|
| `GET LOG 1` | `LOG 1 piezas.csv 120/2048 rows (5%)` y `NEAR_FULL` si está casi llena |
| `SET LOG 1 DELETE 1` | Borra la tabla de piezas |

Cada tabla usa dos archivos que se alternan: al llenarse, se borra la mitad
más antigua. Cuando eso está cerca, la consola lo avisa al empezar cada
muestreo y el dashboard marca la tabla como "casi llena". El número de sesión
no se repite aunque se borren las tablas. Mientras se descarga, el equipo deja
de atender la balanza: mejor hacerlo sin un muestreo en curso.

Columnas de **piezas**: `sesion`, `i` (orden), `t_ms` (desde el inicio),
`peso_g` (salto; negativo si se quitó peso), `estado` (`ok`, `doble_contada`,
`doble_descartada`, `rango_contada`, `rango_descartada`, `retirada`,
`retirada_no_coincide`, `bandeja_fuera`, `vaciada`, `incoherentes`) y
`t_estab_ms` (desde que la lectura se movió hasta que se estabilizó).

### CLOCK: reloj, id 0

| Comando | Efecto |
|---|---|
| `GET CLOCK 0` | Fecha y hora, y su origen: `RTC`, o `MANUAL` si se ajustó sin RTC |
| `SET CLOCK 0 "2026-11-19 10:30"` | Fecha y hora |
| `SET CLOCK 0 2026-11-19` | Solo la fecha |
| `SET CLOCK 0 10:30:00` | Solo la hora |
| `SET CLOCK 0 HOUR 10` | Un campo: `YEAR` (2000..2099), `MONTH`, `DAY`, `HOUR`, `MINUTE`, `SECOND` |

Sin `SAVE`: el RTC conserva la hora. Sin RTC, la hora ajustada se pierde al reiniciar.

### WIFI: redes y dashboard web, ids 0..3

Hasta **4 redes conocidas** (una por id). Al conectar, el equipo busca las
redes disponibles y prueba las conocidas que están al alcance **de mejor a
peor señal**; si una falla (clave, tiempo agotado), pasa a la siguiente. Si
ninguna conecta, o la conexión se pierde, reintenta cada 10 s buscando de
nuevo. Con una sola red conocida conecta directo (sirve para una red oculta).

| Parámetro | Rango | Efecto |
|---|---|---|
| `SSID` | texto, 0..32 (`""` = borrar la red) | Nombre de la red `<n>` |
| `PASS` | texto, 8..40 (`""` = red abierta) | Clave de la red `<n>` |
| `SCAN` | 1 | Buscar las redes disponibles y listarlas |
| `STATE` | solo lectura | 0 OFF, 1 CONNECTING, 2 CONNECTED, 3 RETRY, 4 SCANNING |

| Comando | Efecto |
|---|---|
| `SET WIFI <n> SSID "red"` / `PASS "clave"` | Red conocida `n` (0..3) |
| `SET WIFI 0 SCAN 1` | Lista de redes: `WIFI *  -50 dBm "Planta"` (`*` conocida, `>` en uso, `open` sin clave) |
| `START WIFI 0` | Encender: conectar a la mejor conocida y conectar también al arrancar (se guarda al momento) |
| `STOP WIFI 0` | Apagar la radio y no conectar al arrancar (se guarda al momento) |
| `GET WIFI 0` | Estado, red en uso, IP, señal, MAC, redes conocidas (sin claves), dashboard y telnet |
| `SAVE WIFI 0` | Guarda las 4 redes y si conecta al arrancar |

**En la pantalla**: AJUSTES → **WiFi** muestra arriba si está apagado, las
redes disponibles de mejor a peor señal (`>` en uso, `*` conocida), dos por
pantalla, y abajo las funciones **Apagar** (o **Encender**) y **Buscar**.
Girar desplaza la lista; pulsar marca una función (girar cambia entre las dos,
pulsar la ejecuta); la pulsación larga vuelve. Las
redes se cargan por consola (con el encoder no se escribe una clave).

Encender o apagar el WiFi: en esa misma pantalla, o en el menú **Ajustes →
WiFi → Encender / Apagar** (lo mismo que `START WIFI 0` / `STOP WIFI 0`). Queda guardado: el equipo
arranca con el WiFi como se dejó. Encender sin ninguna red cargada avisa
`Sin redes WiFi` en la pantalla.

Con conexión: dashboard en `http://<IP>/`, esta guía en `http://<IP>/help`
(enlace "Comandos" del dashboard) y estado en JSON en
`http://<IP>/api/status` (de solo lectura). El dashboard descarga además el
registro de campo como CSV (ver `LOG`). La máquina funciona igual con o sin
red.

```
SET WIFI 0 SSID "Planta"
SET WIFI 0 PASS "clave1234"
SET WIFI 1 SSID "Celular"
SET WIFI 1 PASS "otraclave"
START WIFI 0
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
| Un comando | Cualquier comando de dominio: `SET OUT 0 STATE 1`, `SET OUT 1 DUTY 40`... |
| `WAIT <ms>` | Pausa de 0..3600000 ms (1 hora) |
| `WAIT SENSOR <id> <0\|1>` | Espera a que el sensor tenga ese estado |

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

También desde el menú de la pantalla: **Ajustes → Equipo → E/S → Recetas →
Start recipe 0..3** y **Parar todo**. Las recetas se editan solo por consola.

Cómo avanza:
1. Ejecuta un paso por vuelta del programa principal.
2. Un **comando** pasa al siguiente paso cuando la máquina lo da por ejecutado.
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
| `STOP RECIPE n` o `STOP` | Paro seguro (salidas apagadas) y IDLE |
| E-STOP o FAULT | Paro seguro; la receta se aborta |
| Un paso falla (rechazado o bloqueado) | Paro seguro: `[ERR] RECIPE 0 aborted at step 3: command failed` |
| La máquina sale de RUNNING por otro motivo | La receta se detiene |

### 5.5 Precauciones

- **Los WAIT no tienen tiempo máximo.** Si el sensor nunca cambia, la receta
  queda esperando hasta que se pare con `STOP`.
- **La consola sigue activa durante la receta**: un comando escrito a mano se
  ejecuta en medio de ella.
- **Un paso no puede llevar comillas**: no caben comandos con texto
  (`SET WIFI 0 SSID "..."`, `SET SPLASH 0 LINE1 "..."`).
- **Evitar `SAVE` dentro de una receta que se repite**: cada `SAVE` escribe en
  la memoria flash, que tiene vida limitada.
- No hay saltos, condiciones ni variables: la receta es lineal.

### 5.6 Ejemplos

**Marcado: esperar un producto en SENS2, dar un pulso al relé y seguir (sin fin)**

```
SET RECIPE 0 DELETE 0
SET RECIPE 0 ADD "WAIT SENSOR 1 1"
SET RECIPE 0 ADD "SET OUT 0 PULSE 200"
SET RECIPE 0 ADD "WAIT SENSOR 1 0"
SET RECIPE 0 ADD "WAIT 500"
SET RECIPE 0 CYCLES 0
SAVE RECIPE 0
START RECIPE 0
```

Con `SET COUNTER 0 INPUT 1` el contador lleva la cuenta de productos.

**Secuencia temporizada: encender el relé 1 s, la salida PWM al 40 % durante
2 s y apagar (10 veces)**

```
SET RECIPE 1 DELETE 0
SET RECIPE 1 ADD "SET OUT 0 STATE 1"
SET RECIPE 1 ADD "WAIT 1000"
SET RECIPE 1 ADD "SET OUT 0 STATE 0"
SET RECIPE 1 ADD "SET OUT 1 DUTY 40"
SET RECIPE 1 ADD "START OUT 1"
SET RECIPE 1 ADD "WAIT 2000"
SET RECIPE 1 ADD "STOP OUT 1"
SET RECIPE 1 CYCLES 10
SAVE RECIPE 1
```

Para corregir un paso: `GET RECIPE 1` muestra los números y
`SET RECIPE 1 STEP 2 "WAIT 1500"` lo sustituye.

---

## 6. Límites

| Elemento | Límite |
|---|---|
| Sensores | 4 (id 0..3) |
| Salidas | 2 (id 0..1) |
| Contadores | 4 (id 0..3), hasta 1000000 |
| Balanza | 2000 g; calibración con 50..2000 g |
| Registro de campo | 128 sesiones, 2048 piezas, 1280 paquetes, 256 lotes |
| Muestreo | 20 a 500 piezas, de 9 g como mínimo |
| Recetas | 4 × 24 pasos de 40 caracteres |
| Textos en comandos | 40 caracteres |
| Textos CUSTOM | 10 de 16 caracteres |
| Pantalla inicial | 2 líneas de 20 caracteres, hasta 10 s |
| Clave WiFi | 8..40 caracteres o red abierta |
| Contraseña telnet | 8..32 caracteres sin espacios |

Las tablas de sensores y salidas están en `src/config/` (sensors.h,
actuators.h): cambiar el hardware de un proyecto es editar esas
tablas.

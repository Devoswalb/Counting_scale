# Contador de unidades por peso: estrategia general

Decisiones acordadas el 2026-11-21 y revisadas el 2026-12-02. Este documento
**sustituye** al método de recuento, a los datos de producto y al plan de
[contador_por_peso_INICIO.md](contador_por_peso_INICIO.md). Del documento de
inicio sigue vigente la descripción del hardware y de la base, con las
correcciones de las secciones 7 y 9.

Lo marcado **(por confirmar)** es una propuesta que todavía no se ha decidido.

---

## 1. Qué hace el equipo

1. La **cantidad objetivo** del paquete es un parámetro del menú. Es un valor
   libre, no hay lista de cantidades ni de productos, y se guarda: no hay que
   introducirlo cada vez.
2. **Muestreo.** El equipo pide piezas y el operario las pone **de una en una**.
   Con cada pieza el equipo actualiza y muestra la **certeza** con la que podrá
   contar paquetes de la cantidad objetivo vigente. El operario sigue poniendo
   piezas hasta que **termina el muestreo desde el menú**. El equipo no decide
   cuándo parar: solo informa.
   - La estadística del muestreo no depende del objetivo. Si después se cambia
     el objetivo, la certeza se recalcula al instante, **sin repetir la
     muestra**.
3. **Tara de la bolsa**, una sola vez.
4. **Conteo.** El operario llena cada bolsa a ojo y la pesa. Por cada paquete,
   el equipo muestra:
   - la cantidad calculada;
   - la certeza;
   - el peso neto.
5. Si el paquete cumple el objetivo, el equipo da una **señal visual y
   auditiva de conforme**. Si no lo cumple, da otra señal distinta e indica qué
   hacer: añadir, quitar o volver a pesar. El operario corrige a mano y vuelve a
   pesar.

No se elige producto: **la muestra define el conteo**. Un muestreo vale hasta
que el operario hace otro. Los lotes se separan por operario, y esa separación
queda fuera del alcance del equipo: cada muestreo y sus paquetes corresponden a
las piezas de un solo operario.

### Límites

- La cantidad objetivo y el peso de las piezas son libres, siempre que el
  paquete quepa en la célula: `peso_bolsa + objetivo · μ̂ ≤ 2000 g`. Al terminar
  el muestreo el equipo comprueba esto y avisa si no se cumple.
- Peso mínimo por pieza: **9 g**. Con piezas más livianas el equipo avisa al
  terminar el muestreo de que está fuera del rango validado.

## 2. Principios

- **Nunca un paquete con menos unidades.** Contar de más produce un paquete
  corto, y eso es inaceptable. Contar de menos regala una unidad, lo que se
  tolera hasta el límite que fije el usuario. Ante la duda, el equipo avisa y no
  da el paquete por bueno.
- **No regalar unidades por sistema.** Si para garantizar la cantidad hay que
  añadir piezas de más, el equipo lo dice explícitamente y no lo oculta.
- **Los dos riesgos los fija el usuario en el menú** (sección 3.2). El criterio
  es una política interna: no hay una norma ni un cliente que lo imponga.
- **El riesgo, primero.** Antes de construir el modo de conteo se averigua con
  datos reales si el método sirve (fase 2).
- **Cada fase deja algo útil**, aunque las siguientes no lleguen a hacerse.

## 3. Método de recuento

### 3.1 Modelo estadístico (inicial)

La muestra da `m` pesos individuales. Con ellos se calculan la media `μ̂`, la
desviación típica `σ̂` y el coeficiente de variación `CV = σ̂ / μ̂`.

Un paquete de `k` piezas pesa, en media, `k·μ`. La diferencia entre el peso
neto medido `W` y la estimación `k·μ̂` tiene esta varianza:

```
Var(W − k·μ̂) = k·σ² · (1 + k/m)  +  σ_bolsa²  +  σ_balanza²
```

- `k·σ²` es la variación propia de las piezas del paquete.
- `k/m` es el error de la media estimada. Afecta igual a todos los paquetes del
  mismo muestreo, así que sus errores no son independientes entre sí.
- `σ_bolsa` es la variación de peso entre bolsas. La bolsa se tara una sola
  vez, así que la diferencia entre una bolsa y la tarada entra como error en
  cada paquete. **Hay que medirla** (sección 3.5).
- `σ_balanza` es el ruido de la medida, despreciable frente a los demás
  términos (sección 7).

Para cada paquete se calcula la probabilidad de cada cantidad `k` dado el peso
`W`, con una distribución inicial uniforme entre 1 y `⌊(2000 − peso_bolsa) / μ̂⌋`.
En lugar de `σ̂` se usa una **cota superior conservadora** `σ_sup`:

```
P(k | W)  ∝  N( W ;  k·μ̂ ,  k·σ_sup²·(1 + k/m) + σ_bolsa² + σ_balanza² )
```

El nivel de confianza de `σ_sup` es el **95 %** (acordado el 2026-12-03), con
la distribución chi-cuadrado.

Este modelo supone que los pesos de las piezas siguen una distribución normal.
Se comprobará con los datos de la fase 2. Como cada muestreo corresponde a un
solo operario, no se esperan mezclas de cortes distintos.

### 3.2 Criterio de aceptación y parámetros del menú

Hay dos parámetros que el usuario ajusta en el menú:

| Parámetro | Qué limita | Ejemplo de valor |
|---|---|---|
| `riesgo_corto` | Probabilidad máxima de que un paquete aceptado tenga **menos** unidades | **0,1 % (1/1000), valor por defecto acordado** |
| `riesgo_regalo` | Probabilidad máxima de que un paquete aceptado tenga **más** unidades | **5 %, valor por defecto acordado** |

Para cada paquete se calculan `k̂` (el `k` más probable),
`P_corto = P(k < objetivo | W)` y `P_regalo = P(k > objetivo | W)`.

| Resultado | Condición | Señal y mensaje |
|---|---|---|
| **Conforme** | `k̂ = objetivo`, `P_corto ≤ riesgo_corto` y `P_regalo ≤ riesgo_regalo` | Señal de conforme |
| **Faltan** | `k̂ < objetivo` | "Añadir N" |
| **Sobran** | `k̂ > objetivo` | "Quitar N" |
| **Dudoso** | `k̂ = objetivo`, pero se supera algún riesgo | "Dudoso": revisar o pesar en partes |

Con un CV dado, los dos riesgos compiten entre sí. Si se piden los dos muy
bajos, aumentan los paquetes dudosos. El muestreo informa de ello antes de
empezar (sección 3.3).

Los parámetros se cambian en el menú sin contraseña ni mínimo bloqueado.

### 3.3 El muestreo

- **Las piezas se ponen de una en una.** Cada salto estable de peso es una
  pieza. Así se obtienen a la vez la media y la desviación, algo que no se
  consigue pesando las piezas juntas.
- **El operario termina el muestreo desde el menú.** El equipo no impone un
  máximo. Mientras tanto, después de cada pieza muestra:
  - `m`, las piezas que lleva;
  - `μ̂` y el CV;
  - la **certeza para la cantidad objetivo**: la probabilidad de que un paquete
    de `objetivo` piezas resulte **conforme** con los riesgos fijados, calculada
    con `σ_sup`;
  - la **cantidad máxima viable**: el paquete más grande cuya certeza llega al
    **95 %** (acordado el 2026-12-03) con esos riesgos.
- **Mínimo de piezas: 20.** El equipo no deja terminar el muestreo antes,
  porque `σ̂` no sería fiable.
- **Al terminar**, el equipo comprueba el límite de 2000 g y resume el
  resultado. Por ejemplo: "objetivo 50: 96 % conformes; máximo viable: 38".
- **Las piezas de la muestra no se pierden:** después van a los paquetes.
- Casos que hay que tratar:
  - **Bandeja llena:** el operario puede vaciarla cuando quiera. El equipo
    detecta la retirada, vuelve a poner el cero y sigue contando.
  - **Dos piezas de golpe:** cada salto se compara con la mediana de los
    anteriores. Si hay dudas, el equipo pregunta. Al principio, cuando todavía
    no hay referencia, hace falta un cuidado especial.
  - **Piezas fuera de rango:** se avisa, y el operario decide si la pieza se
    descarta o cuenta.
  - **Márgenes configurables** (acordado el 2026-12-03): un salto entre
    `Pieza min` y `Pieza max` (de fábrica, 50 % y 150 % de la mediana) es una
    pieza; hasta `Doble max` (250 %) se pregunta "¿doble?"; fuera de esos
    márgenes, "fuera de rango". Los tres se cambian en el menú Muestreo y se
    guardan con los demás ajustes.
- La **muestra debe salir de las piezas del mismo operario** que se van a
  empacar.

### 3.4 Si la certeza no se alcanza

Cuando el CV no permite contar paquetes de la cantidad objetivo con los riesgos
pedidos, el equipo lo dice al terminar el muestreo. Hay tres alternativas, a
evaluar en la fase 3:

- **Pesar el paquete en partes** (por ejemplo, 2 × 25). La certeza mejora mucho
  porque la variación crece con √n.
- **Contar por saltos:** llenar el paquete sobre la balanza contando cada salto,
  como proponía el documento de inicio.
- **Subir `riesgo_regalo`**, aceptando más unidades regaladas.

### 3.5 Variación de las bolsas

La bolsa se tara una sola vez, así que la diferencia de peso entre bolsas se
suma al error de cada paquete. Por ejemplo, con piezas de 10 g y CV del 3 %, un
paquete de 30 tiene una desviación de unos 1,6 g. Si las bolsas varían ±0,5 g,
apenas influye; si varían ±2 g, sí.

Las bolsas **todavía no se han pesado**: es el primer dato que conviene tomar,
y basta una gramera cualquiera.

Propuesta **(por confirmar)**: un paso opcional, "muestra de bolsas", con el
mismo mecanismo que el muestreo. Se pesan de 5 a 10 bolsas vacías de una en
una, el equipo calcula `σ_bolsa` y la guarda. Si no se hace, se usa un valor del
menú.

### 3.6 Tiempos del proceso

**Producción** (dato del 2026-12-03): de **100 a 120 paquetes de cada
producto** seguidos. **Sin pedal:** cada pesada se toma sola cuando la lectura
se estabiliza.

Con tandas de ese tamaño, un muestreo de 40 a 60 piezas (2 a 3 minutos) sale a
1–2 s por paquete. Compensa hacerlo largo: vale para toda la tanda. Una
verificación de 1 de cada 100 equivale a una por tanda, de media; al azar,
algunas tandas no tendrán ninguna **(a decidir en la fase 4 si se exige al
menos una por tanda)**.

**Muestreo.** Cada pieza supone ponerla, esperar a que la lectura se estabilice
(del orden de 0,5 a 1 s) y tomar la siguiente: entre 2 y 3 s por pieza, que se
medirán en la fase 2. Unos 20 s por cada 10 piezas.

**El tamaño de la muestra pesa mucho en la certeza**, por dos motivos:

- el error de la media estimada (`k/m`) afecta a todos los paquetes del
  muestreo a la vez;
- con pocas piezas la cota conservadora `σ_sup` es mucho mayor que `σ̂`. Al
  95 %, `σ_sup` vale 1,37·σ̂ con 20 piezas, 1,23·σ̂ con 40, 1,18·σ̂ con 60 y
  1,13·σ̂ con 100.

Porcentaje de paquetes cuya cantidad no se puede calcular con seguridad (sin
corregir), según el CV, el tamaño del paquete `n` y las piezas de la muestra
`m`:

| CV | n | m = 20 | m = 40 | m = 60 | m = 100 | m = 150 |
|----|---|--------|--------|--------|---------|---------|
| 2 % | 20 | 0,39 % | 0,02 % | ≈ 0 | ≈ 0 | ≈ 0 |
| 2 % | 30 | 3,5 % | 0,51 % | 0,16 % | 0,04 % | 0,02 % |
| 2 % | 50 | 17 % | 5,6 % | 2,7 % | 1,1 % | 0,56 % |
| 3 % | 20 | 5,5 % | 1,4 % | 0,63 % | 0,27 % | 0,16 % |
| 3 % | 30 | 16 % | 6,2 % | 3,5 % | 1,9 % | 1,2 % |
| 3 % | 50 | 36 % | 20 % | 14 % | 9,0 % | 6,5 % |

Ejemplo: con CV del 2 % y paquetes de 30, pasar de 20 a 60 piezas de muestra
(alrededor de 1,5 a 2 minutos más) reduce los paquetes problemáticos de 3,5 %
a 0,16 %. El mínimo de 20 piezas protege la estadística, pero en la práctica
compensa seguir hasta que la certeza mostrada deje de mejorar. Por eso el
muestreo muestra la certeza en vivo y el operario decide cuándo terminar.

**Conteo de cada paquete.** El tiempo del equipo es solo la pesada: poner la
bolsa, estabilizar y leer el resultado, de 1 a 2 s. El resto depende del
operario:

- llenar la bolsa a ojo;
- corregir cuando el equipo indica "faltan" o "sobran". La mayoría de estas
  correcciones vendrán de lo lejos que quede el llenado a ojo, no del método;
- revisar los paquetes "dudosos": su proporción es la de la tabla anterior.

**Verificación periódica.** Contar a mano un paquete de 30 a 50 piezas lleva
entre 30 y 60 s. Con 1 de cada 100, eso añade de 0,3 a 0,6 s por paquete de
media.

Las cifras de tiempo son estimaciones. La fase 2 medirá los tiempos reales,
que quedan en `t_estab_ms` y en las marcas de tiempo de los registros
(sección 6).

## 4. Calidad del corte

El CV de cada muestreo es la nota de calidad del corte: un corte cuidadoso da
poca variabilidad. Se expresa también de forma práctica, como la **cantidad
máxima viable** de la sección 3.3.

Como referencia, para que menos de 1 de cada 1000 paquetes se cuente mal sin
corregir, con una muestra de `m = 2n` y sin contar la bolsa:

| Paquete | CV máximo |
|---------|-----------|
| 20 | 2,8 % |
| 30 | 2,3 % |
| 50 | 1,7 % |

Y el porcentaje de paquetes que se cuentan mal sin corregir, con `m = 2n`:

| CV | n = 20 | n = 30 | n = 50 |
|----|--------|--------|--------|
| 2 % | ≈ 0 | 0,02 % | 0,39 % |
| 3 % | 0,23 % | 1,3 % | 5,4 % |
| 5 % | 6,8 % | 14 % | 25 % |
| 8 % | 25 % | 35 % | 47 % |

Son ejemplos para dimensionar. El equipo calcula estas cifras con el objetivo,
el `m` y los riesgos reales de cada caso. Los umbrales de la nota se fijarán con
los datos de la fase 2.

## 5. Modos del equipo

| Modo | Función |
|---|---|
| Balanza | Pesar y tarar. Sustituye a una gramera de precisión. |
| Calibración | Factor de escala con la pesa de 200 g y prueba de linealidad guiada. |
| Muestreo | Piezas de una en una, certeza en vivo y fin desde el menú. Incluye la muestra de bolsas opcional. |
| Conteo de paquetes | Cantidad calculada, certeza, peso, señal de conforme y avisos. **Implementado** (2026-12-03), ver abajo. |
| Verificación | Dentro del conteo: cada cierto número de paquetes, el equipo pide al operario el **conteo manual** del paquete y lo registra. Genera los datos que validan el método (sección 6.4). |
| Conteo a granel | Piezas pequeñas y uniformes (etiquetas): muestra en bloque, estimación con margen. **Implementado** (2026-12-06), ver 5.2. |
| Conteo por saltos | Respaldo (sección 3.4). Solo si la fase 3 lo justifica. |

### 5.1 Conteo de paquetes (implementado)

- Usa el modelo del último muestreo terminado, con su objetivo y sus riesgos.
- La bolsa vacía se tara una vez al empezar.
- **Sin pedal**: un paquete está en la bandeja cuando la lectura supera media
  pieza (`μ̂/2`). Cada lectura estable se evalúa sola.
- **Correcciones con el paquete encima**: una lectura estable que se aparta
  `μ̂/2` o más de la anterior es una nueva pesada (`intento` + 1) del mismo
  paquete. Retirar el paquete lo cierra.
- **Verificación al cerrar** el paquete, al azar (sección 6.4). Se pide en todos
  los veredictos, también en los conformes. Si el conteo manual no coincide con
  `k̂`: alarma, registro y frecuencia reforzada.
- Cada pesada se registra cuando ya no puede cambiar (al llegar la siguiente, al
  cerrar o con el conteo manual).

### 5.2 Conteo a granel (implementado)

Para piezas pequeñas y uniformes (etiquetas sueltas), decidido el 2026-12-06.
Es un modo aparte: no usa el muestreo pieza a pieza, porque una etiqueta pesa
casi lo mismo que el ruido de la balanza.

- **Muestra en bloque**: `n` piezas contadas a mano, pesadas a la vez:
  `μ̂ = W_ref / n`. La variación entre piezas no se puede medir así: se usa un
  **CV supuesto** (configurable, 2 % de fábrica).
- Varianza de `W − k·μ̂`:
  `v(k) = k·σ²·(1 + k/n) + σ_bal²·(1 + k²/n²)`, con `σ = CV·μ̂` y `σ_bal` el
  ruido de una lectura estable (configurable, 20 mg de fábrica, **por medir**).
- **Ampliación de la muestra**: una lectura con más piezas que la muestra cuya
  cantidad más probable tiene `P(k̂ | W) ≥ 99 %` pasa a ser la muestra. Se pide
  el 99 % (no el 95 %) porque un error se arrastra a todas las estimaciones
  siguientes. La pantalla indica hasta cuántas piezas se puede llegar en cada
  paso (`σ_k ≤ 0,5 / z₀,₉₉₅`).
- **Límite físico**: la suma de `k` piezas varía `√k·CV` piezas, así que la
  cantidad exacta solo se distingue hasta unas `(0,19 / CV)² / 2` piezas. Con
  CV 1 % la muestra crece hasta unas 150–190; con CV 2 %, apenas pasa de 40–50.
  Además hace falta `μ̂ ≳ 7·σ_bal`. Más allá, el resultado es una estimación con
  margen al 95 %, que depende sobre todo del error de `μ̂`
  (`CV/√n` y `σ_bal/W_ref`): una muestra inicial mayor (100) lo reduce más que
  la ampliación cuando el CV es alto.
- Objetivo opcional: aviso cuando `k̂ − margen ≥ objetivo`.
- **Pendiente**: medir `σ_bal` en el equipo y el CV real de las etiquetas (con
  una balanza de precisión, o contando a mano montones estimados). El granel no
  se registra en el registro de campo.

## 6. Registro de datos de campo

### 6.1 Para qué

- **Validar el modelo** con datos reales: ver si los pesos son normales, si
  `σ_sup` es conservadora y si se cumplen los riesgos.
- Ajustar los valores por defecto y los umbrales de la nota.
- Recoger cada caso raro para convertirlo en una prueba (sección 8).

Los datos se descargan desde el **dashboard WiFi** como CSV. Ese archivo se
guarda en el repositorio, en `data/campo/`, y se analiza aquí.

Para validar el método hace falta saber la cantidad real de algunos paquetes.
Eso lo dan las **verificaciones periódicas** (sección 6.4). Sin esos datos solo
se puede comprobar que el modelo es coherente consigo mismo, no que acierta.

### 6.2 Tablas propuestas

Son tres tablas relacionadas por `sesion`. Una sesión es un muestreo más los
paquetes contados con él. **Implementadas** las tres (2026-12-03).

**`sesiones`**: una fila por muestreo.

| Campo | Tipo | Descripción |
|---|---|---|
| `sesion` | u16 | Identificador correlativo |
| `inicio` | fecha y hora | Del RTC |
| `fin` | fecha y hora | Fin del muestreo (la fila se escribe entonces) |
| `duracion_s` | u32 | Duración del muestreo |
| `fw` | texto | Versión del firmware |
| `cal_id` | u16 | Calibración vigente |
| `objetivo` | u16 | Cantidad objetivo |
| `riesgo_corto` | ppm | Parámetro del menú |
| `riesgo_regalo` | ppm | Parámetro del menú |
| `m` | u16 | Piezas aceptadas en la muestra |
| `media_g` | 0,01 g | `μ̂` |
| `sd_g` | 0,01 g | `σ̂` |
| `sd_sup_g` | 0,01 g | `σ_sup` |
| `cv` | 0,01 % | |
| `sd_bolsa_g` | 0,01 g | Medida o del menú |
| `pieza_min_pct`, `pieza_max_pct`, `doble_max_pct` | % | Márgenes de las preguntas |
| `lecturas_s` | u8 | Ritmo del HX711 |
| `certeza_obj` | 0,1 % | Certeza mostrada al terminar el muestreo |
| `max_viable` | u16 | Cantidad máxima viable |
| `excede_capacidad`, `piezas_ligeras` | 0/1 | Avisos al terminar |
| `abandonada` | 0/1 | Se empezó otro muestreo o se canceló sin terminar |

La tara de la bolsa se registrará con los paquetes: en el muestreo no se usa.

**`piezas`**: una fila por salto durante el muestreo, incluidos los rechazados.

| Campo | Tipo | Descripción |
|---|---|---|
| `sesion` | u16 | |
| `i` | u16 | Orden |
| `t_ms` | u32 | Desde el inicio de la sesión |
| `peso_g` | 0,01 g | Salto estable |
| `estado` | enum | `ok`, `doble_contada`, `doble_descartada`, `rango_contada`, `rango_descartada`, `retirada` (última pieza quitada), `retirada_no_coincide`, `bandeja_fuera`, `vaciada`, `incoherentes` |
| `t_estab_ms` | u16 | Desde que la lectura se movió hasta que se estabilizó |

**`paquetes`**: una fila por pesada, incluidas las repesadas tras corregir.

| Campo | Tipo | Descripción |
|---|---|---|
| `sesion` | u16 | |
| `paquete` | u16 | Correlativo dentro de la sesión |
| `intento` | u8 | 1 = primera pesada; 2 o más = tras corregir |
| `t` | fecha y hora | |
| `peso_neto_g` | 0,01 g | |
| `k_calc` | u16 | `k̂` |
| `p_k` | 0,01 % | `P(k̂ │ W)` |
| `p_corto` | ppm | |
| `p_regalo` | ppm | |
| `resultado` | enum | `conforme`, `faltan`, `sobran`, `dudoso` |
| `k_real` | u16 | Conteo manual (modo verificación); vacío si no hay |
| `t_estab_ms` | u16 | |

El campo `t_estab_ms` y la secuencia de intentos permiten medir el tiempo por
paquete y la proporción de paquetes corregidos.

### 6.3 Almacenamiento y descarga

- **Dónde:** la partición de datos de `min_spiffs` (128 KB), con **LittleFS**.
  Registros binarios de tamaño fijo (sesión 72 bytes, pieza 16, paquete 32).
- **Rotación:** cada tabla son dos archivos; solo se añade al final, que es lo
  que menos desgasta la flash. Al llenarse el actual se borra el anterior: se
  pierde la mitad más antigua. El equipo avisa antes (consola al empezar el
  muestreo, dashboard y `GET LOG`).
- **Capacidad:** 128 sesiones, 2048 piezas y 1280 paquetes. Con muestreos de
  40–60 piezas, unas 35–50 sesiones de piezas entre descargas.
- **Descarga:** el dashboard WiFi tiene un enlace por tabla (`/datos/sesiones.csv`,
  `/datos/piezas.csv`, `/datos/paquetes.csv`) que convierte los registros a CSV
  al vuelo (con la fecha del equipo en el nombre), y un botón para borrar las
  tablas, protegido con la misma contraseña que telnet. Por consola, `GET LOG`
  y `SET LOG <id> DELETE 1`.
- **Lecturas en bruto** (80 muestras/s): no caben en la memoria. Se pueden
  emitir en directo por telnet o por serie durante una sesión de prueba y
  guardarlas en el PC con un script de `tools/`. Sirven para las pruebas de
  reproducción (sección 8).
- **Alternativa con más capacidad:** un lector de tarjeta microSD por SPI. No
  hace falta para la fase 2 **(por confirmar)**.

### 6.4 Verificaciones periódicas

- El equipo pide al operario que cuente a mano **uno de cada N paquetes**. N es
  un parámetro del menú (100 de fábrica). **Implementado** (2026-12-03): tras un
  fallo, 1 de cada 5 durante 50 paquetes (los dos, parámetros del menú).
- Propuesta: elegir el paquete **al azar**, con una media de 1 de cada N, y no
  siempre el número 100, 200, etc. Así el operario no sabe de antemano cuál se
  va a revisar y no llena ese con más cuidado.
- El paquete verificado **se pide aunque haya salido conforme**. Los paquetes
  con faltantes que se dan por buenos solo aparecen entre los conformes.
- El conteo manual se introduce con el encoder y se guarda en `k_real`.
- **Si el conteo manual no coincide con el calculado**, el equipo da una alarma,
  lo registra y pasa a verificar con más frecuencia durante un tiempo. La
  frecuencia y la duración serán parámetros del menú.

**Cuánto tarda en validar.** Para afirmar con un 95 % de confianza que los
paquetes cortos son menos de 1 de cada 1000 hacen falta unos **3000 paquetes
verificados sin fallos**. Con 1 de cada 100 eso son unos 300 000 paquetes
producidos. Por eso la verificación 1/100 sirve como **vigilancia continua**, y
la validación inicial de la fase 5 necesita una frecuencia mucho mayor (por
ejemplo, 1 de cada 1 o 1 de cada 5) durante una campaña limitada.

## 7. Balanza y calibración

- **Capacidad:** célula de **2 kg**, ya disponible. El HX711 **todavía no
  está**. El paquete en su bolsa debe caber en ese margen (sección 1). La muestra no limita la capacidad, porque la bandeja se
  puede vaciar.
- **Resolución mostrada: 0,1 g.** Con el HX711 y una célula de 2 kg, el ruido
  real es de unos 0,02–0,05 g, así que el segundo decimal no es estable. Los
  registros guardan 0,01 g para el análisis.
- **Muestreo:** HX711 a 80 muestras/s, para que la detección de estabilidad
  tenga suficientes lecturas. Muchos módulos vienen a 10/s (pin `RATE` a GND):
  el firmware mide el ritmo al arrancar y se adapta (8 lecturas en 300 ms a
  80/s; 5 lecturas en unos 400 ms a 10/s), pero cada pieza tarda más en
  registrarse. Conviene poner `RATE` a VCC.
- **Calibración implementada (fase 1):** tarar en vacío, poner la pesa y
  `Calibrar` con sus gramos (`SET SCALE 0 CAL 200`); `Guardar calibr.` la
  conserva. Con la célula conectada al revés el factor sale negativo y se lee
  bien igualmente. Al encender, la primera lectura estable se toma como cero si
  está a menos de 200 g del cero calibrado.
- **El recuento y el CV no dependen de la calibración absoluta.** Los dos son
  cocientes, así que un error del factor de escala se cancela. Lo que importa
  es la **linealidad**, el **ruido** y la **estabilidad del cero**.
- **Calibración con la única pesa disponible, de 200 g:**
  1. Factor de escala con la pesa de 200 g. El cero lo da la tara.
  2. **Linealidad por incrementos:** se pone la pesa de 200 g sobre precargas
     crecientes de peso desconocido pero estable (botellas cerradas, objetos)
     hasta unos 2 kg. Si la balanza es lineal, la pesa debe leer lo mismo con
     cualquier precarga. Las diferencias dan la curva de corrección.
  3. Lo mismo con un **objeto pequeño** de peso constante (tornillo, tuerca),
     para comprobar la zona en la que trabaja el muestreo.
  - El equipo guía el procedimiento y guarda la corrección.
  - Se descarta usar agua y una jeringa como patrón: la graduación tiene un
    error del 2–5 %, la densidad cambia con la temperatura, hay evaporación, y
    los errores se suman en cada llenado.
- Hay que manipular la pesa de 200 g con pinzas o guantes y guardarla en su
  estuche.

## 8. Arquitectura del software

- **Núcleo de cálculo independiente del hardware.** Detección de estabilidad,
  clasificación de saltos, estadística de la muestra, modelo de certeza y ciclo
  de los modos van en C++ puro. Este núcleo:
  - recibe muestras `(tiempo, gramos)` y devuelve eventos;
  - no sabe nada del HX711, de la pantalla ni del RTOS;
  - se compila en el ESP32 y en el PC.
- **Pruebas con datos reales.** Las sesiones grabadas (lecturas en bruto y
  CSV de campo) se guardan y se reproducen en pruebas nativas, además de las
  secuencias simuladas. Cada caso raro que aparezca en uso se convierte en una
  prueba.
- **Registro:** módulo propio sobre LittleFS que recibe los eventos del núcleo.
  El dashboard web solo lee los registros.
- **Integración con la base:** el driver del HX711, el módulo de balanza, la
  pantalla del operario, el menú, el dashboard web y los comandos `SCALE` se
  apoyan en la infraestructura de `firmware_V100`.

## 9. Relación con `firmware_V100`

- **Este repositorio se crea como clon de `firmware_V100`, con su historial**, y
  la base queda como remoto (`base`). Las mejoras de la base se traen con
  `git merge`.
- **Punto de partida:** la rama `main` actual de la base, no `94b4fa4`. Desde
  ese commit la base ha añadido WiFi, consola telnet, OLED y el dashboard.
- **Dónde se hace cada cambio:**
  - Los cambios genéricos (consola, menú, red, persistencia, pantalla) se hacen
    en `firmware_V100` y llegan aquí por merge. El **sistema de archivos y la
    descarga de CSV por el dashboard** son genéricos: conviene hacerlos en la
    base.
  - Aquí solo van los cambios específicos de la balanza.
  - Así se reducen los conflictos.
- **Se conserva todo menos los motores** (decisión del 2026-12-02). Esto
  sustituye a la tabla de la sección 4 del inventario,
  [inventario_firmware_V100.md](inventario_firmware_V100.md), que proponía
  quitar también recetas, actuadores y contadores.
  - Se mantienen: pantalla OLED/LCD, RTC, encoder, zumbador, LED, E-STOP,
    WiFi, telnet, dashboard web, sensores, recetas, actuadores y contadores por
    entrada.
  - Se quitan con los motores: los finales de carrera HOME1/HOME2, que solo
    sirven a los motores, y el paso `WAIT MOTOR` de las recetas.
  - El nombre del módulo de conteo de paquetes debe evitar `counter` y `COUNT`,
    que siguen ocupados (inventario, sección 7).
- **Los motores se borran en el clon** (decisión del 2026-12-02). Cuando la
  base cambie archivos de motores habrá conflictos en el `merge`, que se
  resuelven a mano.
- **Antes del clon**, el usuario hace commit de los cambios pendientes en
  `firmware_V100`.
- **E-STOP:** se conserva el código. Por ahora la entrada lleva un **puente** a
  GND, porque no habrá pulsador.
- **Pantalla del operario: OLED 128x64.** La LCD sigue admitida por la base,
  pero las pantallas de muestreo y conteo se diseñan para la OLED.
- **Más adelante:** batería de litio y su control (sección 9.1).

### 9.1 Cambios de pines (aprobados el 2026-12-02)

Al quitar los motores quedan libres los GPIO 16, 17, 18, 19, 23 (motores), 13 y
14 (HOME1/HOME2). El 27 ya estaba libre.

| Función | GPIO | Antes | Nota |
|---|---|---|---|
| HX711 DOUT | 19 | Motor 1 DIR | |
| HX711 SCK | 18 | Motor 1 STEP | |
| Libre | 13, 14, 16, 17, 23, 27 | | Sin pedal (2026-12-03). El 14 emite una señal al arrancar: solo como entrada |
| I2C (pantalla, RTC) | 21 / 22 | igual | Sin cambio |
| Encoder A / B / pulsador | 32 / 33 / 25 | igual | Sin cambio |
| Zumbador | 26 | igual | Sin cambio |
| E-STOP | 4 | igual | Sin cambio |
| LED de estado | 2 | igual | Sin cambio |
| Relé / PWM | 5 / 15 | igual | Sin cambio |
| Sensores | 34, 35, 36, 39 | igual | Sin cambio |

**Batería, más adelante.** Con WiFi activa, el ADC2 no funciona: la tensión de
la batería tiene que leerse con un pin del ADC1 (32 a 39). Todos están
ocupados: 32 y 33 por el encoder y 34 a 39 por los sensores. Hay dos opciones:

- un medidor de carga por I2C (por ejemplo, de la familia MAX17048), que no
  ocupa pines y mide mejor el estado de carga;
- liberar una de las entradas analógicas de los sensores (36 o 39).

Las señales de estado del cargador, si las hay, pueden ir a 16 y 17.
- Las máscaras de parámetros ya son de 64 bits.
- Más adelante, cuando la base se estabilice, puede convenir sacar el núcleo
  común a una librería compartida.

## 10. Fases

| Fase | Entrega | Qué se obtiene |
|---|---|---|
| 0 | Clon de la base sin motores, con los pines nuevos y las pruebas pasando. Mientras llega el HX711: núcleo de cálculo con pruebas nativas | Una base limpia sobre la que trabajar |
| 1 | HX711 (por comprar) y célula de 2 kg, modos balanza y calibración | La balanza de precisión que no hay |
| 2 | Modo muestreo con certeza en vivo; registro LittleFS y descarga CSV; muestra de bolsas | El **CV real** y la variación de las bolsas; la nota de calidad desde el primer día |
| 3 | Análisis de los datos | Normalidad, modelo de certeza ajustado, valores por defecto, si hace falta el respaldo |
| 4 | Modo conteo de paquetes y modo verificación | El objetivo principal |
| 5 | Pruebas de banco y de campo con el modo verificación | Criterio de aceptación (sección 11) |

## 11. Criterio de aceptación

Prueba de campo con **verificación de alta frecuencia** (sección 6.4): N
paquetes contados a mano frente al equipo. Se exige:

- 0 paquetes cortos dados por conformes;
- 0 paquetes ambiguos sin aviso;
- unidades regaladas dentro de `riesgo_regalo`.

N se elige según el riesgo que se acepte. Como referencia, 0 fallos en 300
paquetes solo permite afirmar, con un 95 % de confianza, que fallan menos del
1 %; para afirmar menos del 0,1 % hacen falta unos 3000. También se miden el
tiempo por paquete y la proporción de paquetes que hay que corregir.

## 12. Fuera de alcance por ahora

- El concepto de lote, y la separación de las piezas por operario.
- Identificación de operario o lote en el equipo.
- Batería de litio y su control: se añadirá más adelante.
- Selección de producto.
- Historial de producción a largo plazo. El registro de la sección 6 sirve para
  validar el método, no como registro de producción.

## 13. Pendiente

- El modelo de certeza (sección 3.1) es una propuesta inicial que se validará
  con los datos de la fase 2.
- Variación de peso de las bolsas, y si se mide con el equipo o se introduce a
  mano.
- Tiempos reales del muestreo y de cada pesada (sección 3.6), en la fase 2.
- Frecuencia y duración de la verificación reforzada tras un fallo.
- Lectura del HX711: hoy se consulta desde el bucle principal (una conversión
  por vuelta). Si el bucle tarda más que el periodo del HX711 se pierden
  lecturas; pasar a una tarea FreeRTOS propia si se mide que ocurre.

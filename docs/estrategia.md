# Contador de unidades por peso: estrategia general

Decisiones acordadas el 2026-11-21, antes de empezar la implementación. Este
documento **sustituye** al método de recuento (secciones 2 y 3) y al plan
(sección 10) de [contador_por_peso_INICIO.md](contador_por_peso_INICIO.md). Del
documento de inicio sigue vigente la descripción del hardware y de la base, con
las correcciones de las secciones 6 y 8.

---

## 1. Qué hace el equipo

1. Al empezar cada lote u operario se toma una **muestra pesando las piezas de
   una en una**. Con ella el equipo calcula la estadística del lote y califica
   la calidad del corte.
2. El operario elige la **cantidad objetivo** del paquete: 20, 30 o 50.
3. El operario llena los paquetes **a ojo** y los **pesa de uno en uno**. Por
   cada paquete, el equipo muestra:
   - la cantidad calculada;
   - el grado de certeza;
   - el peso.
4. Si la cantidad no es la del objetivo, o la certeza está por debajo del
   límite, el equipo **avisa**. El operario quita o añade unidades a mano y
   vuelve a pesar.

No se elige producto: **la muestra define el lote**. Los productos actuales
(12, 15 y 20 g nominales) y los que vengan se tratan igual.

## 2. Principios

- **Nunca un paquete con menos unidades.** Contar de más produce un paquete
  corto, y eso es inaceptable. Contar de menos regala una unidad, lo que se
  tolera si ocurre poco. Ante la duda, el equipo avisa y no da el paquete por
  bueno.
- **No regalar unidades por sistema.** Si para garantizar la cantidad hay que
  añadir piezas de más, el equipo lo dice explícitamente y no lo oculta.
- **El riesgo, primero.** Antes de construir el modo de conteo se averigua con
  datos reales si el método sirve (fase 2).
- **Cada fase deja algo útil**, aunque las siguientes no lleguen a hacerse.

## 3. Método de recuento

### 3.1 Modelo estadístico (inicial)

La muestra da `m` pesos individuales. Con ellos se calculan la media `μ̂`, la
desviación típica `σ̂` y el coeficiente de variación `CV = σ̂ / μ̂`.

Un paquete de `k` piezas pesa, en media, `k·μ`. La diferencia entre el peso
medido `W` y la estimación `k·μ̂` tiene esta varianza:

```
Var(W − k·μ̂) = k·σ² · (1 + k/m)  +  σ_balanza²
```

- `k·σ²` es la variación propia de las piezas del paquete.
- `k/m` es el error de la media estimada. Afecta **igual a todos los paquetes
  del lote**, así que sus errores no son independientes entre sí.
- `σ_balanza` es el ruido de la medida. Es despreciable frente a los otros dos
  términos (sección 6).

Para cada paquete se calcula la probabilidad de cada cantidad `k` dado el peso
`W`, con una distribución inicial uniforme en torno a `W / μ̂`:

```
P(k | W)  ∝  N( W ;  k·μ̂ ,  k·σ̂²·(1 + k/m) + σ_balanza² )
```

- **Cantidad calculada:** el `k` más probable.
- **Certeza mostrada:** `P(k̂ | W)`, la probabilidad de que la cantidad
  calculada sea exacta.
- **Criterio de aceptación:** el paquete es válido si `k̂ = objetivo` **y**
  `P(k < objetivo | W) ≤ 1 − certeza_mínima`. Este es el criterio que mide el
  riesgo de faltantes.
- **La certeza mínima la ajusta el usuario.** En la práctica ese ajuste reparte
  el riesgo entre paquetes con faltantes y unidades regaladas.

Este modelo supone que los pesos de las piezas siguen una distribución normal.
Se comprobará con los datos de la fase 2 y se ajustará si hace falta.

### 3.2 Qué determina la viabilidad

La precisión **no depende del peso nominal**. Depende del CV y del tamaño del
paquete `n`. La tabla da el porcentaje de paquetes cuya cantidad se calcula mal
cuando no se corrige nada, con una muestra de `m = 2n` piezas:

| CV | n = 20 | n = 30 | n = 50 |
|----|--------|--------|--------|
| 2 % | ≈ 0 | 0,02 % | 0,39 % |
| 3 % | 0,23 % | 1,3 % | 5,4 % |
| 5 % | 6,8 % | 14 % | 25 % |
| 8 % | 25 % | 35 % | 47 % |

Con los avisos y las correcciones del operario, la tasa de paquetes con
faltantes que se dan por buenos baja mucho. A cambio aumenta el número de
paquetes que hay que retocar. Los valores reales de CV se obtendrán en la fase
2.

### 3.3 La muestra: el ritual de cada lote

- **Las piezas se ponen de una en una.** Cada salto estable de peso es una
  pieza. Así se obtienen a la vez la media y la desviación, algo que no se
  consigue pesando las piezas juntas.
- **El tamaño de la muestra es adaptativo.** El equipo sigue pidiendo piezas
  ("faltan N") hasta que la estimación es suficiente para la cantidad objetivo
  y la certeza elegidas. Hay un mínimo, del orden de 20 piezas, para que `σ̂`
  sea fiable, y un máximo que se fijará más adelante. Al calcular la certeza se
  usa una **cota superior conservadora de σ**, no `σ̂` directamente.
- **Al terminar la muestra**, el equipo informa de si el objetivo es alcanzable.
  Por ejemplo: "con este lote, paquetes de 50: certeza máxima del 96 %".
- **Las piezas de la muestra no se pierden:** después van a los paquetes.
- Casos que hay que tratar:
  - **Bandeja llena:** el operario puede vaciarla cuando quiera. El equipo
    detecta la retirada, vuelve a poner el cero y sigue contando.
  - **Dos piezas de golpe:** cada salto se compara con la mediana de los
    anteriores. Si hay dudas, el equipo pregunta. Al principio, cuando todavía
    no hay referencia, hace falta un cuidado especial.
  - **Piezas fuera de rango:** se avisa, y el operario decide si la pieza se
    descarta o cuenta.

### 3.4 Si la certeza no se alcanza

Cuando el CV del lote no permite contar paquetes de `n` con la certeza pedida,
el equipo lo dice al terminar la muestra. Hay tres alternativas, a evaluar en la
fase 3:

- **Pesar el paquete en partes** (por ejemplo, 2 × 25). La certeza mejora mucho
  porque la variación crece con √n.
- **Contar por saltos:** llenar el paquete sobre la balanza contando cada salto,
  como proponía el documento de inicio. Admite hasta `k` piezas por vez,
  mientras `k < (w_min − 2·tol) / (w_max − w_min)`.
- **Aceptar unidades regaladas** a cambio de la certeza.

## 4. Calidad del corte

El CV de cada muestra es la nota de calidad del corte: un corte cuidadoso da
poca variabilidad. Se expresa también de forma práctica, como **el paquete más
grande que se puede contar con fiabilidad con ese corte**. Como referencia,
para menos de 1 paquete mal contado por cada 1000 sin corregir:

| Paquete | CV máximo |
|---------|-----------|
| 20 | 2,8 % |
| 30 | 2,3 % |
| 50 | 1,7 % |

Los umbrales de la nota se fijarán con los datos de la fase 2. La
identificación del operario y del lote queda **fuera del equipo**: se registra
por otro proceso manual.

## 5. Modos del equipo

| Modo | Función |
|---|---|
| Balanza | Pesar y tarar. Sustituye a una gramera de precisión. |
| Calibración | Factor de escala con la pesa de 200 g y prueba de linealidad guiada. |
| Muestra / calidad | El ritual del lote: estadística, nota del corte, paquete máximo viable. |
| Conteo de paquetes | Cantidad calculada, certeza, peso y avisos. |
| Conteo por saltos | Respaldo (sección 3.4). Solo si la fase 3 lo justifica. |

## 6. Balanza y calibración

- **Capacidad:** el paquete más pesado es 50 × 20 g = 1 kg, más la bolsa o la
  bandeja. Hace falta una **célula de 2 kg**, o de 3 kg si la bandeja es pesada.
  La muestra no limita la capacidad, porque la bandeja se puede vaciar.
- **Resolución mostrada: 0,1 g.** Con el HX711 y una célula de 2 kg, el ruido
  real es de unos 0,02–0,05 g, así que el segundo decimal no es estable. Tampoco
  hace falta: el peso de un paquete ya varía en torno a 1,6 g o más solo por las
  piezas.
- **Muestreo:** HX711 a 80 muestras/s, para que la detección de estabilidad
  tenga suficientes lecturas.
- **El recuento y el CV no dependen de la calibración absoluta.** Los dos son
  cocientes, así que un error del factor de escala se cancela. Lo que importa
  es la **linealidad**, el **ruido** y la **estabilidad del cero**.
- **Calibración con la única pesa disponible, de 200 g:**
  1. Factor de escala con la pesa de 200 g. El cero lo da la tara.
  2. **Linealidad por incrementos:** se pone la pesa de 200 g sobre precargas
     crecientes de peso desconocido pero estable (botellas cerradas, objetos)
     hasta unos 2 kg. Si la balanza es lineal, la pesa debe leer lo mismo con
     cualquier precarga. Las diferencias dan la curva de corrección.
  3. Lo mismo con un **objeto pequeño** de 10–20 g y peso constante (tornillo,
     tuerca), para comprobar la zona en la que trabaja el modo muestra.
  - El equipo guía el procedimiento y guarda la corrección.
  - Se descarta usar agua y una jeringa como patrón: la graduación tiene un
    error del 2–5 %, la densidad cambia con la temperatura, hay evaporación, y
    los errores se suman en cada llenado.
- Hay que manipular la pesa de 200 g con pinzas o guantes y guardarla en su
  estuche.

## 7. Arquitectura del software

- **Núcleo de cálculo independiente del hardware.** Detección de estabilidad,
  clasificación de saltos, estadística de la muestra, modelo de certeza y ciclo
  de los modos van en C++ puro. Este núcleo:
  - recibe muestras `(tiempo, gramos)` y devuelve eventos;
  - no sabe nada del HX711, de la pantalla ni del RTOS;
  - se compila en el ESP32 y en el PC.
- **Pruebas con datos reales.** Las sesiones grabadas con el equipo (lecturas
  en bruto) se guardan y se reproducen en pruebas nativas, además de las
  secuencias simuladas. Cada caso raro que aparezca en uso se convierte en una
  prueba.
- **Integración con la base:** el driver del HX711, el módulo de balanza, la
  pantalla del operario y los comandos `SCALE` se apoyan en la infraestructura
  de `firmware_V100`.

## 8. Relación con `firmware_V100`

- **Este repositorio se crea como clon de `firmware_V100`, con su historial**, y
  la base queda como remoto (`base`). Las mejoras de la base se traen con
  `git merge`.
- **Punto de partida:** la rama `main` actual de la base, no `94b4fa4`. Desde
  ese commit la base ha añadido WiFi, consola telnet, OLED y el dashboard.
- **Dónde se hace cada cambio:**
  - Los cambios genéricos (consola, menú, red, persistencia, pantalla) se hacen
    en `firmware_V100` y llegan aquí por merge.
  - Aquí solo van los cambios específicos de la balanza.
  - Así se reducen los conflictos.
- **Se quitan** los motores, los finales de carrera y lo que no se use. Cuando
  la base modifique archivos que aquí se han borrado habrá conflictos, que se
  resuelven a mano.
- Más adelante, cuando la base se estabilice, puede convenir sacar el núcleo
  común a una librería compartida.
- El inventario de la base está en
  [inventario_firmware_V100.md](inventario_firmware_V100.md). Las máscaras de
  parámetros ya son de 64 bits. Para reducir los conflictos se propone excluir
  motores y demás bloques con interruptores de compilación añadidos a la base,
  en lugar de borrarlos en el clon.

## 9. Fases

| Fase | Entrega | Qué se obtiene |
|---|---|---|
| 0 | Inventario de la base; clon y limpieza (sin motores) con las pruebas pasando | Una base limpia sobre la que trabajar |
| 1 | Hardware (célula de 2 kg + HX711), modos balanza y calibración | La balanza de precisión que no hay |
| 2 | Modo muestra: estadística, nota del corte, grabación de sesiones en bruto | El **CV real** por lote y operario; la nota de calidad desde el primer día |
| 3 | Análisis de los datos | Normalidad, modelo de certeza ajustado, paquetes viables, si hace falta el respaldo |
| 4 | Modo conteo de paquetes | El objetivo principal |
| 5 | Pruebas de banco y de campo | Criterio de aceptación (sección 10) |

## 10. Criterio de aceptación

Prueba de campo: **N paquetes contados a mano frente al equipo**. Se exige 0
paquetes cortos dados por buenos y 0 ambiguos sin aviso. N se elige según el
riesgo que se acepte. Como referencia, 0 fallos en 300 paquetes solo permite
afirmar, con un 95 % de confianza, que fallan menos del 1 %. También se miden
el tiempo por paquete y la proporción de paquetes que hay que corregir.

## 11. Fuera de alcance por ahora

- Historial y almacenamiento de registros.
- Identificación de operario o lote en el equipo (se hace por otro proceso).
- Selección de producto.

## 12. Pendiente

- El modelo de certeza (sección 3.1) es una propuesta inicial que se validará
  con los datos de la fase 2.
- Umbrales de la nota de calidad y certeza mínima por defecto.
- Tamaño máximo de la muestra adaptativa.
- Pantalla para el operario: LCD 20x4 u OLED 128x64 (la base admite las dos).
- Lectura del HX711: en una tarea FreeRTOS propia o con interrupción, según la
  duración medida del bucle principal (inventario, sección 5).
- Pines del HX711 (19/18) y del pedal (13): hoy los ocupan los motores y HOME1,
  y quedan libres al quitarlos.

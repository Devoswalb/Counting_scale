# Contador de unidades por peso: documento de inicio

Proyecto nuevo, derivado del firmware `firmware_V100`. Este documento es el punto
de partida: qué problema resuelve, el método de recuento, el hardware, qué se
reutiliza de la base y el plan de trabajo.

---

## 1. Objetivo

> **Nota (2026-12-02):** la cantidad objetivo y el peso de las piezas son libres,
> dentro de la capacidad de 2000 g de la célula. Las cifras de piezas y paquetes
> de las secciones 2 y 3 son solo ejemplos del razonamiento original. El método
> vigente está en [estrategia.md](estrategia.md).

Armar paquetes de una cantidad de unidades que fija el usuario, con un producto
cortado a mano, con estas condiciones:

- **Nunca entregar un paquete con menos unidades** de las indicadas.
- **No regalar unidades**: el recuento debe ser exacto, no "por si acaso".
- Registrar cada paquete: unidades, peso neto, hora.

## 2. Por qué no basta con pesar el paquete completo

La variación de cada pieza se acumula. Con piezas de 9 a 11 g:

| Peso total | Unidades posibles      |
|------------|------------------------|
| 300 g      | 28 a 33 (300/11 … 300/9) |
| 500 g      | 46 a 55                |

Para **garantizar** al menos 30 unidades solo por peso, el paquete debería pesar
más de 319 g (29 piezas de 11 g). Con 10 g de media eso supone **unas 2 unidades
regaladas por paquete** de 30 y unas 4 en el de 50. Descartado.

## 3. Método: contar incrementos de peso

El operario pone las piezas en la balanza **de una en una o en pequeños grupos**.
El sistema espera a que la lectura se estabilice y clasifica cada **salto** de
peso. El error no se acumula: cada salto se interpreta por separado.

Con un peso por pieza entre `w_min` y `w_max` y una tolerancia de medida `tol`,
un salto `Δ` corresponde a `k` piezas si:

```
k · w_min − tol  ≤  Δ  ≤  k · w_max + tol
```

Los intervalos de `k` y `k+1` no se solapan mientras:

```
k · w_max + tol  <  (k+1) · w_min − tol     ⇔     k < (w_min − 2·tol) / (w_max − w_min)
```

Con `w_min = 9`, `w_max = 11` y `tol = 0,5 g`: **k ≤ 3 piezas por vez** sin
ambigüedad.

| k | Salto aceptado    |
|---|-------------------|
| 1 | 8,5 … 11,5 g      |
| 2 | 17,5 … 22,5 g     |
| 3 | 26,5 … 33,5 g     |

Reglas:

- Un salto fuera de todos los intervalos se trata como **ambiguo**: aviso (LCD y
  zumbador) y el operario retira o añade hasta volver a un estado claro. Nunca se
  "redondea".
- Un salto negativo resta piezas, con la misma clasificación.
- `w_min`, `w_max` y `tol` son **parámetros configurables** que se ajustan con
  los datos reales (sección 6). Cuanto menor sea la variación real, más piezas
  por vez admite el método.

### Detección de lectura estable

- Muestreo del HX711 a 10 u 80 muestras/s.
- Ventana móvil: la lectura es **estable** cuando `máx − mín < umbral` (p. ej.
  0,3 g) durante un tiempo mínimo (p. ej. 300 ms).
- Solo se clasifica el salto entre dos lecturas estables consecutivas.
- La mesa debe aislarse de vibraciones; si no, subir el umbral o el tiempo.

### Ciclo de un paquete

```
LISTO (tara hecha, bolsa o bandeja vacía)
   │  saltos estables → recuento
   ▼
LLENANDO  ── salto ambiguo ──► AVISO (corregir) ──► LLENANDO
   │  recuento = objetivo
   ▼
COMPLETO  (aviso: listo para cerrar) ── recuento > objetivo ──► "retirar N"
   │  se retira la bolsa (peso ≈ 0, estable)
   ▼
REGISTRO (hora, unidades, peso neto) → tara automática → LISTO
```

## 4. Hardware

- ESP32 DevKit (el mismo módulo que la base).
- **Célula de carga de 1–2 kg** (un paquete de 50 pesa unos 550 g más la bolsa)
  y **amplificador HX711** de 24 bits. Resolución esperable: unos 0,1 g.
- LCD 20x4 I2C, encoder con pulsador, zumbador, LED de estado y E-STOP (de la base).
- Opcional: pedal o pulsador para "paquete listo / cancelar".

Pines propuestos (sin motores quedan libres 13, 14, 16–19, 23 y 27):

| Función        | GPIO |
|----------------|------|
| HX711 DOUT     | 19   |
| HX711 SCK      | 18   |
| Pulsador/pedal | 13   |
| I2C SDA / SCL  | 21 / 22 |
| Encoder A/B/SW | 32 / 33 / 25 |
| Zumbador       | 26   |
| E-STOP         | 4    |
| LED de estado  | 2    |

Montaje: la célula, sobre una base rígida y con protección mecánica de
sobrecarga; el cableado del HX711, corto y apantallado.

## 5. Qué se toma de `firmware_V100`

Partir del commit `94b4fa4` (rama `esp32-migration`) en un **repositorio nuevo**.

**Se reutiliza:**

- FSM con estados de seguridad, E-STOP y watchdog.
- Lenguaje de comandos (parser, clasificador, validación por la tabla de
  capacidades), consola con niveles, `HELP`, respuesta `OK`.
- Configuración persistente por secciones (NVS) y `FACTORY`.
- LCD, menú con encoder, pantalla inicial, aviso de comandos bloqueados.
- LED de estado, zumbador, reloj RTC (hora de los registros).
- Pruebas nativas (`tools/run_native_tests.py`) y guías de `tools/`.

**Se quita:** motores (`stepper_driver`, `motor`, `domain_motor`), finales de
carrera HOME1/HOME2, y lo que no se use de actuadores, sensores y recetas.

**Se añade:**

- `drivers/hx711/`: lectura del amplificador (no bloqueante).
- `modules/scale/`: tara, calibración (factor con una pesa patrón), lectura
  estable.
- `modules/counter/`: clasificación de saltos, ciclo del paquete, registro.
- `domains/domain_scale.cpp`: comandos (sección 7).
- Pantalla del operario: recuento grande, objetivo, peso neto, avisos.

## 6. Datos que hay que medir antes de fijar parámetros

1. Pesar **al menos 100 piezas reales una a una** (balanza de 0,1 g), de varios
   lotes y operarios.
2. Calcular mínimo, máximo, media y desviación típica.
3. Fijar `w_min` / `w_max` con margen sobre el mínimo y el máximo observados.
4. Medir el ruido de la balanza montada (desviación con el plato vacío) para
   fijar `tol` y el umbral de estabilidad.

Con esos datos se recalcula cuántas piezas por vez admite el método (sección 3).

## 7. Comandos previstos (borrador)

```
GET SCALE 0                   peso neto, estado, recuento
SET SCALE 0 TARE 1            tara
SET SCALE 0 CAL <g>           calibrar con una pesa patrón de <g> gramos
SET SCALE 0 TARGET 30|50      objetivo del paquete
SET SCALE 0 WMIN 90           peso mínimo por pieza (décimas de g)
SET SCALE 0 WMAX 110          peso máximo por pieza (décimas de g)
SET SCALE 0 TOL 5             tolerancia (décimas de g)
SAVE SCALE 0
GET COUNT 0                   paquetes del turno, último paquete
```

**Atención:** la base usa máscaras de 32 bits para los parámetros y ya ocupa 30.
Antes de añadir parámetros: ampliar las máscaras a 64 bits (`BIT64`) o liberar
los que no se usen al quitar los motores.

## 8. Pruebas

- Nativas: clasificación de saltos con secuencias simuladas (ruido, asentamiento,
  1 a 3 piezas por vez, retiradas, saltos ambiguos, deriva lenta) y un doble del
  HX711.
- En banco: pesas patrón para la linealidad, deriva en 1 hora, repetibilidad de
  la tara.
- En campo: **N paquetes contados a mano frente al sistema**. Criterio de
  aceptación: **0 paquetes con faltantes** y 0 ambiguos sin aviso; medir el
  tiempo por paquete.

## 9. Riesgos

- Vibraciones o corrientes de aire: lectura que no se estabiliza o saltos falsos.
- Deriva térmica de la célula: re-tara automática al retirar cada paquete.
- Piezas fuera de rango (muy pequeñas o grandes): se detectan como ambiguas;
  conviene un aviso específico.
- El operario echa demasiadas piezas de golpe: aviso de ambigüedad y corrección.

## 10. Plan

1. Repositorio nuevo desde `firmware_V100` @ `94b4fa4`; quitar los motores;
   compilar y pasar las pruebas.
2. Driver HX711 y módulo de balanza: lectura, tara, calibración, estabilidad
   (con pruebas nativas).
3. Recogida de datos de piezas (sección 6) y ajuste de parámetros.
4. Contador por incrementos y ciclo del paquete (con pruebas).
5. Pantalla del operario y comandos `SCALE`.
6. Registro de paquetes (consola; después, almacenamiento o red).
7. Pruebas de banco y de campo con el criterio de aceptación.

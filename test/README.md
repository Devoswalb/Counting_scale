# Pruebas de firmware_ctrl

Desde la raíz del repositorio:

```powershell
python tools/run_native_tests.py
```

El ejecutor utiliza un compilador instalado: g++, clang++ o Visual C++ Build Tools
(detectado mediante vswhere en Windows). No descarga dependencias ni necesita una
placa. Los ejecutables y objetos quedan en `.pio/tests/native/`.

Se compilan cuatro ejecutables: `test_base` (lenguaje de comandos, FSM, LED de estado,
reloj, actuadores y sensores), `test_persistence` (configuración por
secciones sobre una NVS simulada en memoria), `test_console` (niveles de la
consola, prompt y dominio CONSOLE) y `test_weigh_core` (núcleo de cálculo de la
balanza, sin dependencias). Pueden ejecutarse grupos concretos con
`--group numbers`, `ids`, `led` (LED de estado), `input`, `fsm`, `clock`, `output`, `sensor`,
`ui` (pantalla inicial), `recipe`, `wifi`, `counter`, `persistence`, `console`, `weigh` o `fieldlog`. Siempre se compilan los archivos de producción utilizados en las
pruebas, sin mantener copias de su implementación.

Cobertura actual:

- Lenguaje de comandos: números con signo y límites de 32 bits; todas las
  palabras reservadas (desde las tablas de nombres); formas de 1 a 5 tokens;
  tokenización, comillas, textos de hasta 20 caracteres y rechazo de entradas
  inválidas antes de la validación semántica.
- Recepción serie: CR/LF/CRLF, desbordamiento, borrado, flechas, secuencias CSI
  interrumpidas, fragmentos y orden del prompt.
- FSM: estados IDLE / RUNNING / FAULT / E-STOP, comandos permitidos en cada
  uno, paro seguro, GET genérico, resultado de cada comando (OK / error /
  bloqueado) y respuesta "OK" por consola.
- HELP (resumen y detalle por dominio) y FACTORY (confirmación, plazo, estados,
  fallo de escritura).
- Reloj (fechas, formatos, registros del RTC), actuadores digitales y PWM,
  sensores (antirrebote, escalado, histéresis, contador) con sus dominios.
- Driver LED original (TIME/DUTY, reaplicación en marcha) y patrón del LED de
  estado en cada estado de la máquina.
- Pantalla inicial (tiempo, contenido, dominio SPLASH), formato de las líneas
  del menú, elección de pantalla (OLED / LCD) por dirección I2C y páginas del
  dashboard (producción, E/S, sistema).
- Recetas: análisis de pasos, edición (ADD, STEP, INSERT, DELETE, CYCLES, SAVE),
  ejecución completa con esperas por tiempo y sensor durante varios ciclos,
  paso fallido, STOP, FAULT y reglas de arranque.
- Persistencia por secciones sobre una NVS simulada: primera carga, escritura
  solo de lo que cambia, daño aislado, versiones, tamaños, importación del
  formato v5, reset de fábrica y claves obsoletas.
- Consola: niveles, prefijos, recorte, prompt, cuenta de mensajes y dominio
  CONSOLE.
- Contadores: flancos reales de un sensor, pausa, borrado, reasignación,
  recuento del sensor puesto a cero, dominio COUNTER y su aparición en el JSON.
- Consola por red: contraseña oculta y límite de intentos, tiempos máximos,
  edición de línea, filtrado de la negociación telnet y de las teclas, comandos
  con origen red, copia de la salida y contraseña en el dominio CONSOLE.
- Núcleo de la balanza (`src/lib/weigh_core`): lectura estable (mesetas,
  asentamiento, deriva), muestreo pieza a pieza (dobles, fuera de rango,
  retiradas, vaciado de la bandeja), estadística y cota superior de σ, modelo
  de conteo (cantidad, riesgos, veredicto, certeza para el objetivo, cantidad
  máxima viable), una simulación de 20 000 paquetes y la cadena completa desde
  lecturas en bruto.
- Sesión de muestreo: espera del cero, mínimo de piezas, preguntas pendientes,
  recálculo al cambiar el objetivo o los riesgos, avisos de capacidad, de
  piezas ligeras y de primeras piezas incoherentes, y la pantalla del muestreo
  (textos y líneas de 20 caracteres como máximo); márgenes configurables de
  las preguntas.
- HX711 y calibración: protocolo serie con un HX711 simulado (bits, signo,
  pulsos de ganancia, saturación), calibración con masa conocida (también con
  la célula al revés y casos rechazados), cero al encender y detección de
  lecturas estables a 10 y 80 lecturas/s. El driver con pines y el módulo de
  balanza dependen de Arduino y se prueban en el equipo.
- Registro de campo (`test_field_log`, grupo `fieldlog`): tablas rotativas
  sobre un sistema de archivos en memoria (rotación, aviso de casi llena,
  registro a medias tras un corte), filas de sesión y de pieza a partir de un
  muestreo real, número de sesión tras reiniciar y tras borrar, y CSV (filas,
  fechas, decimales, columnas, envío a trozos) y filas de paquete. LittleFS y
  la descarga web se prueban en el equipo.
- Conteo de paquetes (en `test_weigh_core`): espera de la bolsa, conforme,
  faltan y sobran, correcciones encima de la balanza, cierre al retirar,
  verificación (coincide, falla, refuerzo), frecuencias al azar, pesadas
  entregadas al registro en su momento, parada y muestreo nuevo, y su pantalla.
- Conteo a granel (en `test_weigh_core`): muestra en bloque (rechazos),
  varianza, ampliación de la muestra y su techo, estimación con margen de un
  montón, bandeja vacía, fuera de capacidad, aviso del objetivo y su pantalla.
- WiFi: conexión, reintentos, pérdida de red, dominio WIFI (validación, la
  clave nunca se muestra) y JSON del dashboard; el driver WiFi y el servidor
  web se sustituyen por dobles.

GPIO, reloj, puerto serie y NVS se sustituyen por
dobles en `native/`; el resto es el código de producción. Quedan fuera:

- la tabla de capacidades real y la tabla del menú: usan inicializadores
  designados que MSVC no compila en C++14, así que las pruebas usan tablas
  simuladas y su comprobación es la compilación para el ESP32 (y la validación
  de la tabla de capacidades al arrancar);
- LCD, encoder y pulsador.

La compilación para el dispositivo se verifica por separado:

```powershell
pio run -e esp32dev
```

Si PlatformIO no está en PATH, en la instalación habitual de Windows:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -e esp32dev
```

Si Windows bloquea un ejecutable de pruebas recién compilado ("Una directiva de
Control de aplicaciones bloqueó este archivo"), es Smart App Control: decide por
reputación y no admite excepciones por archivo. Las alternativas son compilar en
WSL o en un servidor de integración continua.

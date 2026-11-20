# Pruebas de firmware_ctrl

Desde la raíz del repositorio:

```powershell
python tools/run_native_tests.py
```

El ejecutor utiliza un compilador instalado: g++, clang++ o Visual C++ Build Tools
(detectado mediante vswhere en Windows). No descarga dependencias ni necesita una
placa. Los ejecutables y objetos quedan en `.pio/tests/native/`.

Se compilan tres ejecutables: `test_base` (lenguaje de comandos, FSM, LEDs,
reloj, actuadores, sensores y motores), `test_persistence` (configuración por
secciones sobre una NVS simulada en memoria) y `test_console` (niveles de la
consola, prompt y dominio CONSOLE). Pueden ejecutarse grupos concretos con
`--group numbers`, `ids`, `led`, `input`, `fsm`, `clock`, `output`, `sensor`,
`motor`, `ui` (pantalla inicial), `persistence` o `console`. Siempre se compilan los archivos de producción utilizados en las
pruebas, sin mantener copias de su implementación.

Cobertura actual:

- Conversión decimal con signo y límites de 32 bits, incluyendo desbordamientos.
- Construcción de comandos de 3, 4 y 5 tokens: validar el ID antes de convertirlo
  a `uint8_t` y conservar TIME 32767, 32768 y 60000 hasta el evento.
- Límites de ID, tiempo, duty y estado en el módulo LED; rechazo sin modificar
  otras salidas; lectura de ID inexistente devuelve -1.
- Consulta de tiempo por el handler LED y su texto de respuesta.
- Tokenización, comillas, preservación de texto, límites de línea/token/texto y
  rechazo de entradas inválidas antes de la validación semántica.
- Recepción serial, CR/LF/CRLF, recuperación tras desbordamiento, borrado,
  flechas, secuencias CSI desconocidas o interrumpidas y recepción por fragmentos.

GPIO, reloj, puerto serial y salida de consola se sustituyen por dobles en
`native/`. Se compilan y ejecutan el driver LED, parser, clasificador, evaluador,
recepción serial y cola de eventos reales. En las pruebas de entrada, un doble
de validación semántica acepta el evento y cuenta sus llamadas: permite comprobar
que una línea inválida se rechaza antes de esa etapa, sin copiar reglas de dominio.
La salida de la FSM también se simula. Estas pruebas todavía no ejercitan la
tabla completa de capacidades, validación semántica real, FSM, EEPROM, LCD,
encoder ni pulsador.

La compilación para el dispositivo se verifica por separado:

```powershell
platformio run -e megaatmega2560
```

Si PlatformIO no está en PATH, en la instalación habitual de Windows:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e megaatmega2560
```

Las pruebas de PC no reproducen el `int` de 16 bits del AVR ni sustituyen la
validación funcional en Mega o Wokwi. El firmware usa conversión `strtol` a un
destino de 32 bits y comprueba sus límites explícitamente en ambas plataformas.

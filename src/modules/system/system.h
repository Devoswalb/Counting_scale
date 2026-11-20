#pragma once

#define FIRMWARE_VERSION "1.1.0-esp32"

// Diagnóstico de arranque: versión, motivo del último reinicio y validación
// de la tabla de capacidades (si falla, la máquina pasa a FAULT).
void system_init(void);

// Activa el watchdog del bucle principal: si loop() se bloquea más de
// ~5 s (CONFIG_ESP_TASK_WDT_TIMEOUT_S), el ESP32 se reinicia.
void system_enable_watchdog(void);

// Reinicia el ESP32 tras vaciar la salida serie (no vuelve).
void system_restart(void);

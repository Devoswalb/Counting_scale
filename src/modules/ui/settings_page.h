#pragma once

#include <stddef.h>
#include <stdint.h>
#include "menu.h"

// Página AJUSTES del dashboard: lo que no depende del modo (hora, red y
// estado del equipo) y los accesos a los ajustes generales.
//
//   AJUSTES        14:32      línea 0: título y hora (sin hora: reloj sin ajustar)
//   IP 192.168.1.40           línea 1: red ("WiFi apagada", "WiFi conectando"...)
//   Senal -62dBm  Tel:si      línea 2: con red, señal y telnet; sin red, tiempo encendido
//    Reloj Equipo  E/S        línea 3: funciones
//
// Con FAULT o E-STOP, las líneas 1 y 2 dicen el motivo y qué hacer, y la
// primera función es Rearmar (ui.cpp la deja marcada).
//
// Lee la máquina, la red y el reloj; las funciones las da quien la llama.

// `labels` / `count`: funciones de la página; `selected` la elegida con el
// encoder (-1 si no se está eligiendo).
void settings_page_render(const char *const *labels, unsigned count, int selected, MenuView *view);

// Tiempo encendido en 6 caracteres como máximo: "12m30s", "23h59m", "49d23h".
void format_uptime(uint32_t seconds, char *out, size_t size);

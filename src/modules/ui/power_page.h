#pragma once

#include <stdint.h>
#include "menu.h"

// Página APAGAR del dashboard (la última: un giro a la izquierda desde
// BALANZA). Dos pulsos apagan: el primero deja Apagar marcada (el símbolo se
// invierte) y el segundo apaga. Girar pasa a Cancelar; la pulsación larga o
// 10 s sin tocar lo deshacen.
//
// OLED: el símbolo de encendido en grande, entre la línea 0 y la de
// funciones (sobre la línea 2 si hay algo en curso que se pierde).
// LCD: las mismas líneas en texto.
//
//   APAGAR                      línea 0
//   Pulse dos veces             línea 1 (solo LCD): qué hacer
//   Se pierde la muestra        línea 2: solo si hay algo en curso
//          Apagar               línea 3: funciones

enum class PowerBusy : uint8_t
{
    NONE,  // nada en curso
    COUNT, // muestreo o conteo de paquetes: se pierde la muestra
    BULK   // conteo a granel en curso
};

// `armed`: tras el primer pulso (funciones Apagar / Cancelar); con Apagar
// marcada (`selected` 0) el símbolo va en negativo.
void power_page_format(PowerBusy busy, bool armed, const char *const *labels, unsigned count, int selected,
                       MenuView *view);

// Aviso del apagado automático, sobre cualquier pantalla.
void power_warning_format(uint32_t remaining_s, MenuView *view);

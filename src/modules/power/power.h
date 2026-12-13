#pragma once

#include <stdint.h>

// Encendido y apagado del equipo.
//
// Alimentación: powerbank de 5 V → ESP32 DevKit (VIN) y regulador Pololu
// U1V11A → 3,3 V de los periféricos (HX711, OLED, RTC), con su EN en
// PIN_PWR_EN.
//
// Apagar (power_shutdown): para los modos (las sesiones abiertas quedan como
// abandonadas en el registro de campo), avisa en pantalla y con el buzzer,
// apaga la pantalla, deja en alta impedancia los pines de los periféricos,
// corta sus 3,3 V y duerme el ESP32 (deep sleep). Sin carga, el powerbank se
// apaga solo.
//
// Encender: el pulsador del encoder pone 1k sobre la salida del powerbank
// (lo despierta y el ESP32 arranca) y, si el powerbank no se había apagado,
// despierta al ESP32 del deep sleep (ext0, nivel bajo). En los dos casos el
// equipo arranca desde cero.
//
// Apagado automático: tras PowerConfig::auto_off_min minutos sin uso (tecla,
// comando o cambio de peso); 0 lo desactiva. Los últimos
// POWER_WARNING_MS lo avisan en pantalla (power_auto_off_remaining_ms).

#define POWER_WARNING_MS 30000UL // aviso antes del apagado automático

// Lo antes posible en el arranque: enciende los 3,3 V de los periféricos.
void power_init(void);

// En cada vuelta: apagado automático.
void power_update(void);

// Uso del equipo: reinicia la cuenta del apagado automático.
void power_note_activity(void);

// Milisegundos hasta el apagado automático (UINT32_MAX: desactivado).
uint32_t power_auto_off_remaining_ms(void);

// Tiempo sin uso, en segundos.
uint32_t power_idle_s(void);

// true si este arranque vino de un apagado con el powerbank aún encendido.
bool power_woke_from_sleep(void);

// Apaga el equipo. No vuelve.
[[noreturn]] void power_shutdown(void);

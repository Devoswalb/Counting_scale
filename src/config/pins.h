#pragma once

#include <stdint.h>

// Mapa único de pines para ESP32 DevKit (WROOM).
//
// Evitar: GPIO 6-11 (flash SPI interna).
// Precaución (strapping, condicionan el arranque): GPIO 0, 2, 5, 12, 15.
// Solo entrada, sin pull-up interno: GPIO 34, 35, 36, 39.

// --- Bus I2C: pantalla (OLED a 3,3 V, directa; LCD 20x4 a 5 V, con conversor
// de niveles), RTC DS3231 a 3,3 V y expansor de E/S futuros ---
constexpr uint8_t PIN_I2C_SDA = 21;
constexpr uint8_t PIN_I2C_SCL = 22;

// --- HMI ---
constexpr uint8_t PIN_ENC_A = 32;   // CLK
constexpr uint8_t PIN_ENC_B = 33;   // DT
constexpr uint8_t PIN_ENC_SW = 25;  // pulsador del encoder (INPUT_PULLUP)
constexpr uint8_t PIN_BUZZER = 26;

// --- Seguridad ---
// Parada de emergencia: contacto NC a GND con pull-up interno.
// Activa cuando el pin lee ESTOP_ACTIVE_LEVEL (1 = HIGH: contacto abierto).
constexpr uint8_t PIN_ESTOP = 4;
constexpr uint8_t ESTOP_ACTIVE_LEVEL = 1;

// --- LED de estado (refleja el estado de la máquina, ver modules/led/status_led.h) ---
constexpr uint8_t PIN_LED_STATUS = 2; // LED integrado en la mayoría de DevKits

// --- Actuadores (ver config/actuators.h) ---
constexpr uint8_t PIN_OUT_RELAY1 = 5;  // strapping: pull-up en arranque (relé activo en bajo = apagado)
constexpr uint8_t PIN_OUT_PWM1 = 15;   // strapping: alto durante el arranque

// --- Sensores (ver config/sensors.h) ---
// Solo entrada, sin pull-up interno. 36 y 39 se usan como analógicas: como
// entradas digitales pueden ver pulsos espurios (errata ESP32 3.11).
constexpr uint8_t PIN_SENSOR1 = 34; // digital (pull-up externa)
constexpr uint8_t PIN_SENSOR2 = 35; // digital (pull-up externa)
constexpr uint8_t PIN_SENSOR3 = 36; // analógica (ADC1_CH0, "VP")
constexpr uint8_t PIN_SENSOR4 = 39; // analógica (ADC1_CH3, "VN")

// --- Balanza: amplificador HX711 de la célula de carga (antes motor 1) ---
constexpr uint8_t PIN_HX711_DOUT = 19; // dato (entrada)
constexpr uint8_t PIN_HX711_SCK = 18;  // reloj (salida)

// Sin pedal (2026-12-03): cada pesada se toma al estabilizarse.

// --- Energía (modules/power/power.h) ---
// EN del regulador Pololu U1V11A (3,3 V de los periféricos): alto = encendido.
// RTC GPIO: se mantiene bajo durante el deep sleep. Poner 100k a GND.
// El pulsador del encoder (PIN_ENC_SW, RTC GPIO) además enciende: pone 1k
// sobre la salida del powerbank (lo despierta) y despierta al ESP32 del
// deep sleep; va al GPIO por un diodo Schottky (ánodo en el GPIO).
constexpr uint8_t PIN_PWR_EN = 27;

// GPIO libres: 13, 14, 16, 17 y 23. El 14 emite una señal durante el arranque:
// usarlo solo como entrada. 16 y 17 están reservados para el estado del
// cargador de la batería (futuro). Para más E/S: expansor MCP23017 en el bus I2C.

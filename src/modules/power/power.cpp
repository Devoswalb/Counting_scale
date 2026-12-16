#include "power.h"

#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>

#include "config/machine_config.h"
#include "config/pins.h"
#include "core/fsm/machine.h"
#include "drivers/buzzer/buzzer.h"
#include "modules/bulk/bulk_mode.h"
#include "modules/console/console.h"
#include "modules/display/display.h"
#include "modules/persistence/persistence.h"
#include "modules/packing/packing.h"
#include "modules/sampling/sampling.h"
#include "modules/scale/scale.h"

#define POWER_SETTLE_MS 10            // arranque del U1V11A antes de usar los periféricos
#define POWER_WEIGHT_ACTIVITY_G 2.0f  // un cambio de peso mayor cuenta como uso
#define POWER_RELEASE_WAIT_MS 3000    // espera a que se suelte el pulsador
#define POWER_SOUND_WAIT_MS 1000      // espera a que termine el aviso

static uint32_t last_activity = 0;
static float last_weight_g = 0.0f;
static bool woke = false;

static void on_command(const Event &evt, CommandResult result)
{
    (void)evt;
    (void)result;
    power_note_activity();
}

void power_init(void)
{
    woke = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0;

    // Tras el deep sleep: soltar el EN retenido y devolver el pulsador al
    // modo digital (encoder_init lo configura después).
    gpio_hold_dis(static_cast<gpio_num_t>(PIN_PWR_EN));
    gpio_deep_sleep_hold_dis();
    rtc_gpio_deinit(static_cast<gpio_num_t>(PIN_ENC_SW));

    pinMode(PIN_PWR_EN, OUTPUT);
    digitalWrite(PIN_PWR_EN, HIGH);
    delay(POWER_SETTLE_MS);

    machine_add_command_listener(on_command);
    last_activity = millis();
}

void power_note_activity(void)
{
    last_activity = millis();
}

uint32_t power_idle_s(void)
{
    return (millis() - last_activity) / 1000UL;
}

uint32_t power_auto_off_remaining_ms(void)
{
    const uint16_t minutes = machine_config_get()->power.auto_off_min;
    // Sin límite con un conteo de paquetes abierto (o su lote sin responder).
    if (minutes == 0 || packing_busy())
        return UINT32_MAX;
    const uint32_t limit = static_cast<uint32_t>(minutes) * 60000UL;
    const uint32_t idle = millis() - last_activity;
    return idle >= limit ? 0 : limit - idle;
}

bool power_woke_from_sleep(void)
{
    return woke;
}

void power_update(void)
{
    // Poner o quitar algo de la bandeja es uso, aunque no se toque una tecla.
    const float grams = scale_net_g();
    if (fabsf(grams - last_weight_g) > POWER_WEIGHT_ACTIVITY_G)
    {
        last_weight_g = grams;
        power_note_activity();
    }

    if (power_auto_off_remaining_ms() == 0)
    {
        Console_Print(MSG_LOG, "POWER: %u min idle, shutting down",
                      static_cast<unsigned>(machine_config_get()->power.auto_off_min));
        power_shutdown();
    }
}

// Espera sin disparar el watchdog del loop.
static void wait_ms(uint32_t ms, bool (*until)(void))
{
    const uint32_t start = millis();
    while (millis() - start < ms && !(until && until()))
    {
        buzzer_tick();
        feedLoopWDT();
        delay(5);
    }
}

static bool sound_done(void) { return !buzzer_busy(); }
static bool button_released(void) { return digitalRead(PIN_ENC_SW) == HIGH; }

static void show_shutting_down(void)
{
    MenuView view;
    memset(&view, 0, sizeof(view));
    view.count = MENU_MAX_VISIBLE;
    snprintf(view.lines[1], MENU_LINE_LEN, "Apagando...");
    display_render(&view);
}

// Pines hacia los periféricos en alta impedancia: sin sus 3,3 V no deben
// alimentarse a través de ellos.
static void release_peripheral_pins(void)
{
    Wire.end();
    const uint8_t pins[] = {PIN_I2C_SDA, PIN_I2C_SCL, PIN_HX711_DOUT, PIN_HX711_SCK, PIN_ENC_A, PIN_ENC_B};
    for (uint8_t pin : pins)
        pinMode(pin, INPUT);
    digitalWrite(PIN_BUZZER, LOW);
}

void power_shutdown(void)
{
    Console_Print(MSG_LOG, "POWER: off (encoder button powers on)");

    // Modos: las sesiones abiertas quedan como abandonadas en el registro.
    packing_stop(true);
    bulk_stop();
    sampling_cancel();
    machine_safe_stop_all(); // actuadores apagados

    show_shutting_down();
    buzzer_off();
    wait_ms(POWER_SOUND_WAIT_MS, sound_done);

    // El pulso que confirmó el apagado despertaría al ESP32 en el acto.
    wait_ms(POWER_RELEASE_WAIT_MS, button_released);
    delay(50);

    display_power_off();
    Serial.flush();
    release_peripheral_pins();

    // Periféricos sin alimentación, también durante el deep sleep.
    digitalWrite(PIN_PWR_EN, LOW);
    gpio_hold_en(static_cast<gpio_num_t>(PIN_PWR_EN));
    gpio_deep_sleep_hold_en();

    // Despertar con el pulsador (nivel bajo), si el powerbank no se apaga.
    const gpio_num_t button = static_cast<gpio_num_t>(PIN_ENC_SW);
    rtc_gpio_pullup_en(button);
    rtc_gpio_pulldown_dis(button);
    esp_sleep_enable_ext0_wakeup(button, 0);
    esp_deep_sleep_start();
}

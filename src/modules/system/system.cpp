#include <Arduino.h>
#include <esp_system.h>
#include "system.h"
#include "core/fsm/machine.h"
#include "core/model/domain_capabilities.h"
#include "modules/console/console.h"

static const char *reset_reason_name(esp_reset_reason_t reason)
{
    switch (reason)
    {
    case ESP_RST_POWERON:
        return "POWER-ON";
    case ESP_RST_EXT:
        return "EXTERNAL PIN";
    case ESP_RST_SW:
        return "SOFTWARE";
    case ESP_RST_PANIC:
        return "PANIC";
    case ESP_RST_INT_WDT:
        return "INTERRUPT WATCHDOG";
    case ESP_RST_TASK_WDT:
        return "TASK WATCHDOG";
    case ESP_RST_WDT:
        return "OTHER WATCHDOG";
    case ESP_RST_DEEPSLEEP:
        return "DEEP SLEEP";
    case ESP_RST_BROWNOUT:
        return "BROWNOUT";
    default:
        return "UNKNOWN";
    }
}

const char *system_reset_reason_short(void)
{
    switch (esp_reset_reason())
    {
    case ESP_RST_POWERON:
        return "ENCENDIDO";
    case ESP_RST_EXT:
        return "PIN EN";
    case ESP_RST_SW:
        return "SOFTWARE";
    case ESP_RST_PANIC:
        return "PANIC!";
    case ESP_RST_INT_WDT:
        return "WDT INT!";
    case ESP_RST_TASK_WDT:
        return "WDT TAREA!";
    case ESP_RST_WDT:
        return "WDT!";
    case ESP_RST_DEEPSLEEP:
        return "DEEP SLEEP";
    case ESP_RST_BROWNOUT:
        return "BROWNOUT!";
    default:
        return "?";
    }
}

void system_init(void)
{
    const esp_reset_reason_t reason = esp_reset_reason();
    Console_Print(MSG_FORCE, "Firmware %s", FIRMWARE_VERSION);
    Console_Print(MSG_FORCE, "Reset reason: %s", reset_reason_name(reason));

    if (reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT ||
        reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT ||
        reason == ESP_RST_BROWNOUT)
    {
        Console_Print(MSG_ERR, "Previous run ended abnormally");
    }

    if (!validate_domain_capabilities_table())
    {
        Console_Print(MSG_FORCE, "CONFIG ERROR");
        machine_raise_fault(FAULT_CONFIG);
    }
    else
    {
        Console_Print(MSG_FORCE, "CONFIG ok");
    }
}

void system_restart(void)
{
    Serial.flush(); // que el último mensaje llegue antes de reiniciar
    ESP.restart();
}

void system_enable_watchdog(void)
{
    enableLoopWDT(); // el núcleo lo alimenta en cada vuelta de loop()
}

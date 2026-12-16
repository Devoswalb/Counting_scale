#pragma once

#include <stdint.h>

// Páginas del dashboard de la pantalla local (4 líneas de 20 caracteres:
// caben en la LCD 20x4 y en la OLED). Girar el encoder cambia de página
// (modules/ui/ui.cpp, que compone cada página leyendo los módulos).
//
// Funciones en pantalla: una página puede ofrecer funciones en su última
// línea. Con una sola, pulsar la activa; con dos o más, pulsar entra a elegir
// (girar mueve la marca) y el siguiente pulso activa la elegida. Pulsación
// larga, o 10 s sin tocar, deja de elegir. La pulsación larga fuera de la
// elección abre el menú desde cualquier página.
//
// 0 Balanza: peso en grandes; funciones Tara y Ajustes (modules/ui/scale_page.h).
// 1 Granel: conteo a granel; funciones según la etapa (modules/ui/bulk_page.h).
// 2 Conteo: muestreo y conteo de paquetes; funciones según la etapa
//   (modules/ui/count_page.h).
// 3 Ajustes: hora, red y estado del equipo; funciones Reloj, Sleep y WiFi
//   (redes disponibles, modules/ui/wifi_page.h), o Rearmar y Equipo con
//   FAULT / E-STOP (modules/ui/settings_page.h).
// 4 Apagar: Apagar con confirmación (modules/ui/power_page.h). La última, a un
//   giro a la izquierda de Balanza.

#define DASH_WIDTH 20

typedef enum
{
    DASH_SCALE = 0,
    DASH_BULK,
    DASH_COUNT,
    DASH_SETTINGS,
    DASH_POWER,
    DASH_PAGE_COUNT
} DashboardPage;

// Página siguiente (+1) o anterior (-1), con vuelta.
inline DashboardPage dashboard_next_page(DashboardPage page, int8_t direction)
{
    const int n = DASH_PAGE_COUNT;
    return static_cast<DashboardPage>((static_cast<int>(page) + (direction < 0 ? n - 1 : 1)) % n);
}

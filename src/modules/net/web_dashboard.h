#pragma once

// Dashboard web informativo (solo lectura), servido por el propio ESP32:
//   GET /             página que se refresca sola cada segundo
//   GET /api/status   estado en JSON (modules/net/status_report.h)
// No ofrece ningún control: los comandos siguen siendo cosa de la consola y
// del menú. Lo arranca y lo para modules/net según haya conexión.

void web_dashboard_start(void);
void web_dashboard_stop(void);
void web_dashboard_update(void); // atiende las peticiones pendientes (no bloquea)

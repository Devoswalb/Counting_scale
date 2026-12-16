#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio WIFI: hasta 4 redes conocidas (ids 0..3) y dashboard web informativo.
// Al conectar busca y elige la de mejor señal; si falla, prueba la siguiente.
//
//   SET WIFI <n> SSID "red"   nombre de la red n (1..32 caracteres; "" la borra)
//   SET WIFI <n> PASS "clave" clave WPA2 de la red n (8..40; "" = red abierta)
//   SET WIFI 0 SCAN 1         busca las redes disponibles y las lista
//                             (* = conocida, > = en uso)
//   START WIFI 0              conecta a la mejor conocida (y marca conectar al arrancar)
//   STOP WIFI 0               desconecta (y desmarca conectar al arrancar)
//   SAVE WIFI 0               guarda las 4 redes y la conexión al arrancar
//   GET WIFI 0                estado, red en uso, IP, cobertura, MAC y redes conocidas
//                             (nunca las claves)
//
// Con conexión, el dashboard está en http://<IP>/ (GET WIFI 0 muestra la
// dirección). Los cambios quedan en RAM hasta SAVE. Permitido también en
// FAULT y E-STOP: no mueve nada.

void domain_wifi_init(void); // tras persistence_init: conecta si estaba guardado así

const DomainOps *domain_wifi_ops(void);

void machine_wifi_handle(const Event &evt);

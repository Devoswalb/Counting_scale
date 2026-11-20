#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio WIFI: conexión a una red y dashboard web informativo.
//
//   SET WIFI 0 SSID "red"     nombre de la red (1..32 caracteres)
//   SET WIFI 0 PASS "clave"   clave WPA2 (8..40 caracteres; "" = red abierta)
//   START WIFI 0              conecta (y marca conectar al arrancar)
//   STOP WIFI 0               desconecta (y desmarca conectar al arrancar)
//   SAVE WIFI 0               guarda red, clave y conexión al arrancar
//   GET WIFI 0                estado, red, IP, cobertura y MAC (nunca la clave)
//
// Con conexión, el dashboard está en http://<IP>/ (GET WIFI 0 muestra la
// dirección). Los cambios quedan en RAM hasta SAVE. Permitido también en
// FAULT y E-STOP: no mueve nada.

void domain_wifi_init(void); // tras persistence_init: conecta si estaba guardado así

const DomainOps *domain_wifi_ops(void);

void machine_wifi_handle(const Event &evt);

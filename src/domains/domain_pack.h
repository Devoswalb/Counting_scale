#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio PACK: conteo de paquetes con el último muestreo terminado
// (docs/estrategia.md, secciones 3.2 y 6.4).
//
//   START PACK 0                empieza (hace falta un muestreo terminado)
//   SET PACK 0 TARE 1           tara con la bolsa vacía
//   STOP PACK 0                 termina y resume
//   GET PACK 0                  estado, paquete, última pesada y resumen
//   GET PACK 0 STATE            0 parado, 1 esperando bolsa, 2 sin paquete,
//                               3 paquete en la bandeja, 4 verificando
//   GET PACK 0 COUNT            paquetes cerrados
//   SET PACK 0 KREAL <n>        respuesta a la verificación: piezas contadas a mano
//   SET PACK 0 VERIFY <n>       verificar 1 de cada n paquetes (0 = nunca)
//   SET PACK 0 VBOOST <n>       tras un fallo, 1 de cada n...
//   SET PACK 0 VSPAN <n>        ...durante n paquetes
//   SAVE PACK 0                 guarda VERIFY, VBOOST y VSPAN
//
// El objetivo y los riesgos son los del muestreo (SET SAMPLE 0 TARGET ...).
// Permitido también en FAULT y E-STOP: no mueve nada.

const DomainOps *domain_pack_ops(void);

void machine_pack_handle(const Event &evt);

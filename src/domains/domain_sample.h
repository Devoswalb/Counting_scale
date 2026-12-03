#pragma once

#include "core/fsm/machine.h"
#include "core/model/event_types.h"

// Dominio SAMPLE: muestreo pieza a pieza (docs/estrategia.md, sección 3.3).
//
//   START SAMPLE 0              empieza un muestreo (descarta el anterior)
//   STOP SAMPLE 0               termina el muestreo (mínimo 20 piezas)
//   GET SAMPLE 0                estado, piezas, media, CV, certeza y máximo viable
//   GET SAMPLE 0 STATE          0 sin muestra, 1 esperando cero, 2 en curso,
//                               3 pregunta pendiente, 4 terminado
//   GET SAMPLE 0 COUNT          piezas en la muestra
//   SET SAMPLE 0 ACCEPT 1|0     respuesta a la pregunta: contar o descartar
//   SET SAMPLE 0 TARGET <n>     cantidad objetivo
//   SET SAMPLE 0 RSHORT <ppm>   riesgo_corto (1000 = 1/1000)
//   SET SAMPLE 0 ROVER <ppm>    riesgo_regalo (50000 = 5 %)
//   SET SAMPLE 0 BAGSD <cg>     variación del peso de las bolsas (centésimas de g)
//   SET SAMPLE 0 LOW <%>        pieza aceptada desde LOW % de la mediana (50)
//   SET SAMPLE 0 HIGH <%>       hasta HIGH % (150); más, se pregunta
//   SET SAMPLE 0 DOUBLE <%>     hasta DOUBLE % se pregunta "doble?" (250); más, "fuera de rango"
//   SAVE SAMPLE 0               guarda TARGET, RSHORT, ROVER, BAGSD, LOW, HIGH y DOUBLE
//
// Permitido también en FAULT y E-STOP: no mueve nada.

void domain_sample_init(void); // tras persistence_init y scale_init

const DomainOps *domain_sample_ops(void);

void machine_sample_handle(const Event &evt);

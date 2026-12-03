#pragma once

// Entrada de parada de emergencia.
//
// Cableado recomendado: contacto normalmente cerrado (NC) entre el pin y GND,
// con pull-up interno. Pulsar la seta o cortar el cable abre el contacto,
// el pin pasa a HIGH y la máquina entra en E-STOP (fallo seguro).
//
// IMPORTANTE: esta entrada solo informa al firmware. La parada de emergencia
// real debe cortar la alimentación de los actuadores por hardware.

void estop_init(void);
void estop_update(void);

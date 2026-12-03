#pragma once

#include <stdint.h>
#include <stddef.h>
#include "config/machine_config.h"

// Configuración persistente por secciones (una clave de NVS por sección):
//   cust   textos CUSTOM          out    actuadores
//   sens   umbrales de sensores
//   cons   consola
//   splash pantalla inicial      rcp0..rcp3  recetas
//   wifi   red WiFi                cnt    entradas de los contadores
//   smp    objetivo, riesgos y márgenes del muestreo
//   scl    calibración de la balanza
//   pkg    verificación del conteo de paquetes
//
// Cada sección guarda cabecera (magic, versión, tamaño) + datos + CRC32.
// - Sección ausente, dañada o de otra versión: solo ella vuelve a los valores
//   por defecto.
// - Misma versión pero otro tamaño (filas añadidas o quitadas al final de una
//   tabla): se conservan los datos comunes; el resto toma valores por defecto.
// - Al guardar solo se escriben las secciones que cambiaron.
// Una configuración del formato anterior (v5, claves cfgA/cfgB) se importa una
// vez y se borra.

// Carga la configuración. Devuelve false si el almacenamiento no está
// disponible: la configuración queda solo en RAM (valores por defecto).
bool persistence_init(void);

// Desde los módulos:
const MachineConfig *machine_config_get(void);
MachineConfig *machine_config_edit(void);
void machine_config_mark_dirty(void);
bool machine_config_save(void); // escribe solo las secciones modificadas

// Restablecimiento de fábrica: la sección `key` (o todas con nullptr) vuelve
// a sus valores por defecto, en RAM y en la NVS. Devuelve false si la clave
// no existe o la escritura falla.
bool persistence_reset(const char *key);

// Diagnóstico
typedef enum
{
    SECTION_LOADED = 0,  // leída y válida
    SECTION_RESIZED,     // misma versión, otro tamaño: datos comunes conservados
    SECTION_DEFAULTS,    // ausente, dañada o de otra versión: valores por defecto
    SECTION_MIGRATED     // importada del formato anterior
} SectionStatus;

size_t persistence_section_count(void);
const char *persistence_section_key(size_t index);
SectionStatus persistence_section_status(size_t index);

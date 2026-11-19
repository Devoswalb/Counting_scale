#pragma once

#include <stdint.h>
#include <stddef.h>

// Almacenamiento no volátil por clave (NVS del ESP32).
// Las claves tienen como máximo 15 caracteres.

bool storage_init(void);

// Copia el bloque guardado en `data`. Si la clave no existe o su tamaño
// no coincide, rellena `data` con ceros y devuelve false.
bool storage_read(const char *key, void *data, size_t len);

bool storage_write(const char *key, const void *data, size_t len);

// Tamaño del bloque guardado en `key`; 0 si no existe.
size_t storage_size(const char *key);

bool storage_remove(const char *key);

typedef struct
{
    size_t used_entries;
    size_t free_entries;
    size_t total_entries;
} StorageStats;

bool storage_get_stats(StorageStats *out);

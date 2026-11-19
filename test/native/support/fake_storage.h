#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>
#include "drivers/storage/storage_driver.h"

// NVS simulada en memoria para los tests: implementa storage_driver.h.
void fake_storage_reset(void);
void fake_storage_set_available(bool available);  // storage_init() falla si false
void fake_storage_fail_writes(bool fail);         // storage_write() devuelve false
bool fake_storage_has(const std::string &key);
std::vector<uint8_t> &fake_storage_blob(const std::string &key); // acceso directo (crea si falta)
void fake_storage_put(const std::string &key, const void *data, size_t len);
unsigned fake_storage_writes(const std::string &key); // escrituras desde el último reset

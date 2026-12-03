#pragma once

#include <stddef.h>

// Acceso mínimo a archivos para el registro de campo. En el equipo lo implementa
// LittleFS (modules/field_log); en las pruebas nativas, un sistema en memoria.

namespace flog
{

class LogFs
{
public:
    virtual ~LogFs() {}
    virtual bool append(const char *path, const void *data, size_t len) = 0; // crea si no existe
    virtual long size(const char *path) = 0;                                 // −1 si no existe
    virtual bool read(const char *path, size_t offset, void *buf, size_t len) = 0;
    virtual bool remove(const char *path) = 0;                               // true también si no existía
    virtual bool rename(const char *from, const char *to) = 0;
};

} // namespace flog

#pragma once

#include <stdint.h>

#include "log_fs.h"

// Tabla de registros de tamaño fijo en dos archivos que se alternan:
//
//   <base>.0  el actual, donde se añade
//   <base>.1  el anterior, completo
//
// Solo se añade al final, que es lo que menos desgasta la flash con LittleFS.
// Cuando el actual llega a segment_records, el anterior se borra y el actual
// pasa a ser el anterior: se pierde la mitad más antigua de la tabla. Con
// near_loss() el equipo avisa antes de que ocurra.
//
// Si un corte de luz deja un registro a medias al final del actual, se ignora
// al leer y la siguiente escritura empieza un archivo nuevo.

namespace flog
{

class RotatingLog
{
public:
    static const uint8_t PATH_MAX_LEN = 24;

    RotatingLog(LogFs *fs, const char *base, uint16_t record_size, uint32_t segment_records);

    bool append(const void *record);
    bool read(uint32_t index, void *record) const; // 0 = el más antiguo
    bool read_last(void *record) const;
    bool clear();

    uint32_t count() const;
    uint32_t capacity() const { return 2 * segment_; }
    bool near_loss() const; // la próxima rotación borrará registros (actual ≥ 75 %)
    uint16_t record_size() const { return size_; }

private:
    LogFs *fs_;
    char cur_[PATH_MAX_LEN];
    char old_[PATH_MAX_LEN];
    uint16_t size_;
    uint32_t segment_;

    uint32_t records_in(const char *path) const;
    bool rotate();
};

} // namespace flog

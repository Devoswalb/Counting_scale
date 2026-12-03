#include "rotating_log.h"

#include <stdio.h>

namespace flog
{

RotatingLog::RotatingLog(LogFs *fs, const char *base, uint16_t record_size, uint32_t segment_records)
    : fs_(fs), size_(record_size), segment_(segment_records)
{
    snprintf(cur_, sizeof(cur_), "%s.0", base);
    snprintf(old_, sizeof(old_), "%s.1", base);
}

uint32_t RotatingLog::records_in(const char *path) const
{
    const long bytes = fs_->size(path);
    return bytes > 0 ? static_cast<uint32_t>(bytes) / size_ : 0;
}

bool RotatingLog::rotate()
{
    if (!fs_->remove(old_))
        return false;
    return fs_->rename(cur_, old_);
}

bool RotatingLog::append(const void *record)
{
    const long bytes = fs_->size(cur_);
    if (bytes > 0)
    {
        const bool torn = static_cast<uint32_t>(bytes) % size_ != 0;
        if ((torn || static_cast<uint32_t>(bytes) / size_ >= segment_) && !rotate())
            return false;
    }
    return fs_->append(cur_, record, size_);
}

uint32_t RotatingLog::count() const
{
    return records_in(old_) + records_in(cur_);
}

bool RotatingLog::read(uint32_t index, void *record) const
{
    const uint32_t in_old = records_in(old_);
    if (index < in_old)
        return fs_->read(old_, static_cast<size_t>(index) * size_, record, size_);
    index -= in_old;
    if (index < records_in(cur_))
        return fs_->read(cur_, static_cast<size_t>(index) * size_, record, size_);
    return false;
}

bool RotatingLog::read_last(void *record) const
{
    const uint32_t n = count();
    return n > 0 && read(n - 1, record);
}

bool RotatingLog::clear()
{
    const bool a = fs_->remove(cur_);
    const bool b = fs_->remove(old_);
    return a && b;
}

bool RotatingLog::near_loss() const
{
    return fs_->size(old_) >= 0 && records_in(cur_) * 4 >= segment_ * 3;
}

} // namespace flog

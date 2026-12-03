#include "fake_storage.h"

#include <map>
#include <string.h>

static std::map<std::string, std::vector<uint8_t>> blobs;
static std::map<std::string, unsigned> write_counts;
static bool available = true;
static bool fail_writes = false;
static bool ready = false;

void fake_storage_reset(void)
{
    blobs.clear();
    write_counts.clear();
    available = true;
    fail_writes = false;
    ready = false;
}

void fake_storage_set_available(bool value) { available = value; }
void fake_storage_fail_writes(bool fail) { fail_writes = fail; }
bool fake_storage_has(const std::string &key) { return blobs.count(key) != 0; }
std::vector<uint8_t> &fake_storage_blob(const std::string &key) { return blobs[key]; }

void fake_storage_put(const std::string &key, const void *data, size_t len)
{
    const uint8_t *bytes = static_cast<const uint8_t *>(data);
    blobs[key].assign(bytes, bytes + len);
}

unsigned fake_storage_writes(const std::string &key)
{
    std::map<std::string, unsigned>::const_iterator it = write_counts.find(key);
    return it == write_counts.end() ? 0 : it->second;
}

bool storage_init(void)
{
    ready = available;
    return ready;
}

bool storage_read(const char *key, void *data, size_t len)
{
    memset(data, 0, len);
    std::map<std::string, std::vector<uint8_t>>::const_iterator it = blobs.find(key);
    if (!ready || it == blobs.end() || it->second.size() != len)
        return false;
    memcpy(data, it->second.data(), len);
    return true;
}

bool storage_write(const char *key, const void *data, size_t len)
{
    if (!ready || fail_writes)
        return false;
    fake_storage_put(key, data, len);
    ++write_counts[key];
    return true;
}

size_t storage_size(const char *key)
{
    std::map<std::string, std::vector<uint8_t>>::const_iterator it = blobs.find(key);
    return ready && it != blobs.end() ? it->second.size() : 0;
}

bool storage_remove(const char *key)
{
    return ready && blobs.erase(key) > 0;
}

bool storage_get_stats(StorageStats *out)
{
    out->used_entries = blobs.size();
    out->free_entries = 100;
    out->total_entries = blobs.size() + 100;
    return true;
}

#include "storage_driver.h"

#include <string.h>
#include <Preferences.h>
#include <nvs.h>

static const char *const STORAGE_NAMESPACE = "fw";

static Preferences prefs;
static bool ready = false;

bool storage_init(void)
{
    if (!ready)
        ready = prefs.begin(STORAGE_NAMESPACE, false);
    return ready;
}

bool storage_read(const char *key, void *data, size_t len)
{
    memset(data, 0, len);

    if (!ready || prefs.getBytesLength(key) != len)
        return false;

    return prefs.getBytes(key, data, len) == len;
}

bool storage_write(const char *key, const void *data, size_t len)
{
    if (!ready)
        return false;

    return prefs.putBytes(key, data, len) == len;
}

size_t storage_size(const char *key)
{
    if (!ready || !prefs.isKey(key))
        return 0;
    return prefs.getBytesLength(key);
}

bool storage_remove(const char *key)
{
    if (!ready || !prefs.isKey(key))
        return false;
    return prefs.remove(key);
}

bool storage_get_stats(StorageStats *out)
{
    nvs_stats_t stats;
    if (nvs_get_stats(NULL, &stats) != ESP_OK)
        return false;

    out->used_entries = stats.used_entries;
    out->free_entries = stats.free_entries;
    out->total_entries = stats.total_entries;
    return true;
}

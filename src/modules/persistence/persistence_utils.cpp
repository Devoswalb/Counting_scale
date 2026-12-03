#include "persistence_utils.h"
#include "drivers/storage/storage_driver.h"
#include "modules/console/console.h"
#include "persistence.h"

static const char *status_name(SectionStatus s)
{
    switch (s)
    {
    case SECTION_LOADED:
        return "loaded";
    case SECTION_RESIZED:
        return "resized";
    case SECTION_MIGRATED:
        return "migrated";
    default:
        return "defaults";
    }
}

void Persistence_PrintLayout(void)
{
    Console_Print(MSG_DBG, "Storage layout (NVS, one key per section)");
    for (size_t i = 0; i < persistence_section_count(); i++)
        Console_Print(MSG_DBG, "  %-6s %s", persistence_section_key(i),
                      status_name(persistence_section_status(i)));

    StorageStats stats;
    if (!storage_get_stats(&stats))
    {
        Console_Print(MSG_ERR, "NVS stats unavailable");
        return;
    }

    Console_Print(MSG_DBG, "NVS entries used=%u free=%u total=%u",
                  static_cast<unsigned>(stats.used_entries),
                  static_cast<unsigned>(stats.free_entries),
                  static_cast<unsigned>(stats.total_entries));
}

#include "persistence_utils.h"
#include "drivers/storage/storage_driver.h"
#include "modules/console/console.h"

void Persistence_PrintLayout(uint16_t slot_size)
{
    Console_Print(MSG_LOG, "Storage layout (NVS)");
    Console_Print(MSG_LOG, "--------------------");
    Console_Print(MSG_LOG, "Slot size=%u bytes x2", slot_size);

    StorageStats stats;
    if (!storage_get_stats(&stats))
    {
        Console_Print(MSG_ERR, "NVS stats unavailable");
        return;
    }

    Console_Print(MSG_LOG, "NVS entries used=%u free=%u total=%u",
                  static_cast<unsigned>(stats.used_entries),
                  static_cast<unsigned>(stats.free_entries),
                  static_cast<unsigned>(stats.total_entries));
}

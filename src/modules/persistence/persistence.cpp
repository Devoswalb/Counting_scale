#include "drivers/storage/storage_driver.h"
#include "modules/console/console.h"
#include "config/machine_config.h"
#include "persistence.h"
#include "config_slot.h"
#include "lib/crc32/crc32.h"
#include "persistence_utils.h"

static MachineConfig current_config;
static bool config_dirty = false;

//-----------------------------------------
//---- FORWARDS
//-----------------------------------------

static bool persistence_validate(const ConfigSlot *slot);
bool persistence_load(MachineConfig *out);

//------------------------------------------

void persistence_init(void)
{
    Console_Print(MSG_DBG, "Storage init:");
    if (!storage_init())
        Console_Print(MSG_ERR, "NVS init failed");
    MachineConfig *cfg = machine_config_mutable();

    if (persistence_load(cfg))
    {
        Console_Print(MSG_LOG, "Using stored configuration");
    }
    else
    {
        Console_Print(MSG_LOG, "Loading defaults");

        machine_config_set_defaults(cfg);

        persistence_save(cfg);
    }
    Persistence_PrintLayout(sizeof(ConfigSlot));
}

bool persistence_load(MachineConfig *out)
{
    ConfigSlot a;
    ConfigSlot b;
    storage_read(SLOT_A_KEY, &a, sizeof(ConfigSlot));
    storage_read(SLOT_B_KEY, &b, sizeof(ConfigSlot));

    bool validA = persistence_validate(&a);
    bool validB = persistence_validate(&b);

    if (validA && validB)
    {
        if (a.header.counter >= b.header.counter)
            *out = a.config;
        else
            *out = b.config;

        return true;
    }

    if (validA)
    {
        *out = a.config;
        return true;
    }

    if (validB)
    {
        *out = b.config;
        return true;
    }

    return false;
}

void persistence_save(const MachineConfig *config)
{
    ConfigSlot a;
    ConfigSlot b;
    ConfigSlot slot;

    storage_read(SLOT_A_KEY, &a, sizeof(ConfigSlot));
    storage_read(SLOT_B_KEY, &b, sizeof(ConfigSlot));

    bool validA = persistence_validate(&a);
    bool validB = persistence_validate(&b);

    uint32_t next_counter = 1;
    const char *write_key;

    if (validA && validB)
    {
        if (a.header.counter >= b.header.counter)
        {
            next_counter = a.header.counter + 1;
            write_key = SLOT_B_KEY;
        }
        else
        {
            next_counter = b.header.counter + 1;
            write_key = SLOT_A_KEY;
        }
    }
    else if (validA)
    {
        next_counter = a.header.counter + 1;
        write_key = SLOT_B_KEY;
    }
    else if (validB)
    {
        next_counter = b.header.counter + 1;
        write_key = SLOT_A_KEY;
    }
    else
    {
        next_counter = 1;
        write_key = SLOT_A_KEY;
    }

    slot.header.magic = CONFIG_MAGIC;
    slot.header.version = CONFIG_VERSION;
    slot.header.size = sizeof(MachineConfig);
    slot.header.counter = next_counter;

    slot.config = *config;

    slot.crc = crc32_compute((uint8_t *)&slot.config, sizeof(MachineConfig));

    if (!storage_write(write_key, &slot, sizeof(ConfigSlot)))
    {
        Console_Print(MSG_ERR, "Config save failed (%s)", write_key);
        return;
    }

    Console_Print(MSG_LOG, "Config saved (%s counter=%lu)", write_key, static_cast<unsigned long>(next_counter));
}

static bool persistence_validate(const ConfigSlot *slot)
{
    if (slot->header.magic != CONFIG_MAGIC)
    {
        Console_Print(MSG_DBG, "Invalid magic");
        return false;
    }

    if (slot->header.version != CONFIG_VERSION)
    {
        Console_Print(MSG_DBG, "Invalid version");
        return false;
    }

    if (slot->header.size != sizeof(MachineConfig))
    {
        Console_Print(MSG_DBG, "Invalid config size");
        return false;
    }

    uint32_t crc_calc = crc32_compute(
        (const uint8_t *)&slot->config,
        sizeof(MachineConfig));

    if (crc_calc != slot->crc)
    {
        Console_Print(MSG_DBG, "CRC mismatch");
        return false;
    }

    return true;
}

MachineConfig *machine_config_edit(void)
{
    return &current_config;
}

void machine_config_mark_dirty(void)
{
    config_dirty = true;
}

MachineConfig* machine_config_mutable(void)
{
    return &current_config;
}

const MachineConfig* machine_config_get(void)
{
    return &current_config;
}

bool machine_config_save(void)
{
    if (!config_dirty)
        return true;

    persistence_save(&current_config);

    config_dirty = false;

    return true;
}
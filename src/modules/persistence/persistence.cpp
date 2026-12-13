#include "persistence.h"

#include <string.h>
#include "drivers/storage/storage_driver.h"
#include "lib/crc32/crc32.h"
#include "legacy_config.h"
#include "modules/console/console.h"
#include "persistence_utils.h"

#define SECTION_MAGIC 0x43465331 // "CFS1"
#define MEMBER_SIZE(type, member) sizeof(((type *)0)->member)

typedef struct
{
    uint32_t magic;
    uint16_t version;
    uint16_t size; // bytes de datos que siguen a la cabecera
    uint32_t crc;  // CRC32 de los datos
} SectionHeader;

typedef struct
{
    const char *key; // clave NVS (máx. 15 caracteres)
    uint16_t version;
    size_t offset;   // posición dentro de MachineConfig
    size_t size;
    void (*defaults)(MachineConfig *cfg);
} Section;

// Valores por defecto de una sola receta (cada una es una sección).
template <uint8_t N>
static void defaults_recipe(MachineConfig *cfg)
{
    config_defaults_recipe(cfg, N);
}
#define RECIPE_SECTION(key, n) \
    {key, CONFIG_VER_RECIPE, offsetof(MachineConfig, recipe) + (n) * sizeof(RecipeConfig), sizeof(RecipeConfig), defaults_recipe<n>}

static const Section SECTIONS[] = {
    {"cust", CONFIG_VER_CUSTOM, offsetof(MachineConfig, customer), MEMBER_SIZE(MachineConfig, customer), config_defaults_custom},
    {"out", CONFIG_VER_OUTPUT, offsetof(MachineConfig, out), MEMBER_SIZE(MachineConfig, out), config_defaults_output},
    {"sens", CONFIG_VER_SENSOR, offsetof(MachineConfig, sensor), MEMBER_SIZE(MachineConfig, sensor), config_defaults_sensor},
    {"cons", CONFIG_VER_CONSOLE, offsetof(MachineConfig, console), MEMBER_SIZE(MachineConfig, console), config_defaults_console},
    {"splash", CONFIG_VER_SPLASH, offsetof(MachineConfig, splash), MEMBER_SIZE(MachineConfig, splash), config_defaults_splash},
    RECIPE_SECTION("rcp0", 0),
    RECIPE_SECTION("rcp1", 1),
    RECIPE_SECTION("rcp2", 2),
    RECIPE_SECTION("rcp3", 3),
    {"wifi", CONFIG_VER_WIFI, offsetof(MachineConfig, wifi), MEMBER_SIZE(MachineConfig, wifi), config_defaults_wifi},
    {"cnt", CONFIG_VER_COUNTER, offsetof(MachineConfig, counter), MEMBER_SIZE(MachineConfig, counter), config_defaults_counter},
    {"smp", CONFIG_VER_SAMPLE, offsetof(MachineConfig, sample), MEMBER_SIZE(MachineConfig, sample), config_defaults_sample},
    {"scl", CONFIG_VER_SCALE, offsetof(MachineConfig, scale), MEMBER_SIZE(MachineConfig, scale), config_defaults_scale},
    {"pkg", CONFIG_VER_PACK, offsetof(MachineConfig, pack), MEMBER_SIZE(MachineConfig, pack), config_defaults_pack},
    {"blk", CONFIG_VER_BULK, offsetof(MachineConfig, bulk), MEMBER_SIZE(MachineConfig, bulk), config_defaults_bulk},
    {"pwr", CONFIG_VER_POWER, offsetof(MachineConfig, power), MEMBER_SIZE(MachineConfig, power), config_defaults_power},
};

constexpr size_t SECTION_COUNT = sizeof(SECTIONS) / sizeof(SECTIONS[0]);
static_assert(CONFIG_RECIPE_COUNT == 4, "Una fila RECIPE_SECTION por receta en SECTIONS");

// Claves de secciones que ya no existen: se borran al arrancar.
static const char *const OBSOLETE_KEYS[] = {
    "led",   // LEDs de prueba (sustituidos por el LED de estado, sin configuración)
    "motor", // motores paso a paso (eliminados en la balanza)
};
constexpr size_t SECTION_MAX_DATA = 1024;

static_assert(MEMBER_SIZE(MachineConfig, customer) <= SECTION_MAX_DATA &&
                  MEMBER_SIZE(MachineConfig, out) <= SECTION_MAX_DATA &&
                  MEMBER_SIZE(MachineConfig, sensor) <= SECTION_MAX_DATA &&
                  MEMBER_SIZE(MachineConfig, console) <= SECTION_MAX_DATA &&
                  MEMBER_SIZE(MachineConfig, splash) <= SECTION_MAX_DATA &&
                  sizeof(RecipeConfig) <= SECTION_MAX_DATA &&
                  MEMBER_SIZE(MachineConfig, wifi) <= SECTION_MAX_DATA,
              "Una sección supera SECTION_MAX_DATA: ampliar el buffer");

static MachineConfig current_config;
static bool config_dirty = false;
static uint32_t saved_crc[SECTION_COUNT]; // CRC de lo último escrito/leído
static bool saved_valid[SECTION_COUNT];   // hay una copia válida igual a saved_crc
static SectionStatus status[SECTION_COUNT];

// Buffer de trabajo: cabecera + datos de una sección.
static uint8_t blob[sizeof(SectionHeader) + SECTION_MAX_DATA];

static uint8_t *section_data(const Section &s)
{
    return reinterpret_cast<uint8_t *>(&current_config) + s.offset;
}

//------------------------------------------------------------
// Lectura y escritura de una sección
//------------------------------------------------------------

static bool write_section(size_t i)
{
    const Section &s = SECTIONS[i];
    SectionHeader h;
    h.magic = SECTION_MAGIC;
    h.version = s.version;
    h.size = static_cast<uint16_t>(s.size);
    h.crc = crc32_compute(section_data(s), s.size);

    memcpy(blob, &h, sizeof(h));
    memcpy(blob + sizeof(h), section_data(s), s.size);

    if (!storage_write(s.key, blob, sizeof(h) + s.size))
    {
        Console_Print(MSG_ERR, "Config: write failed (%s)", s.key);
        return false;
    }
    saved_crc[i] = h.crc;
    saved_valid[i] = true;
    return true;
}

static void load_section(size_t i)
{
    const Section &s = SECTIONS[i];
    s.defaults(&current_config);
    saved_valid[i] = false;
    status[i] = SECTION_DEFAULTS;

    const size_t stored = storage_size(s.key);
    if (stored == 0)
    {
        Console_Print(MSG_LOG, "Config %s: not found, defaults", s.key);
        return;
    }

    SectionHeader h;
    if (stored < sizeof(h) || stored > sizeof(blob) || !storage_read(s.key, blob, stored))
    {
        Console_Print(MSG_ERR, "Config %s: unreadable, defaults", s.key);
        return;
    }
    memcpy(&h, blob, sizeof(h));
    const uint8_t *data = blob + sizeof(h);

    if (h.magic != SECTION_MAGIC || stored != sizeof(h) + h.size ||
        crc32_compute(data, h.size) != h.crc)
    {
        Console_Print(MSG_ERR, "Config %s: corrupted, defaults", s.key);
        return;
    }
    if (h.version != s.version)
    {
        Console_Print(MSG_LOG, "Config %s: version %u -> %u, defaults",
                      s.key, static_cast<unsigned>(h.version), static_cast<unsigned>(s.version));
        return;
    }

    if (h.size == s.size)
    {
        memcpy(section_data(s), data, s.size);
        saved_crc[i] = h.crc;
        saved_valid[i] = true;
        status[i] = SECTION_LOADED;
        return;
    }

    // Misma versión, otro tamaño: conservar los datos comunes (filas existentes).
    const size_t common = h.size < s.size ? h.size : s.size;
    memcpy(section_data(s), data, common);
    status[i] = SECTION_RESIZED;
    Console_Print(MSG_LOG, "Config %s: size %u -> %u, kept %u bytes",
                  s.key, static_cast<unsigned>(h.size), static_cast<unsigned>(s.size),
                  static_cast<unsigned>(common));
}

// Escribe las secciones cuyo contenido difiere de lo guardado.
static bool save_changed(void)
{
    bool ok = true;
    for (size_t i = 0; i < SECTION_COUNT; i++)
    {
        const Section &s = SECTIONS[i];
        const uint32_t crc = crc32_compute(section_data(s), s.size);
        if (saved_valid[i] && crc == saved_crc[i])
            continue;
        if (write_section(i))
            Console_Print(MSG_LOG, "Config %s saved", s.key);
        else
            ok = false;
    }
    return ok;
}

//------------------------------------------------------------
// Importación del formato anterior (v5)
//------------------------------------------------------------

static bool legacy_valid(const LegacyConfigSlot *slot)
{
    return slot->header.magic == LEGACY_CONFIG_MAGIC &&
           slot->header.version == LEGACY_CONFIG_VERSION &&
           slot->header.size == sizeof(LegacyMachineConfigV5) &&
           crc32_compute(reinterpret_cast<const uint8_t *>(&slot->config), sizeof(LegacyMachineConfigV5)) == slot->crc;
}

static bool legacy_import(void)
{
    const bool has_a = storage_size(LEGACY_SLOT_A_KEY) > 0;
    const bool has_b = storage_size(LEGACY_SLOT_B_KEY) > 0;
    if (!has_a && !has_b)
        return false;

    static LegacyConfigSlot a, b; // estáticos: no ocupar la pila
    const bool valid_a = storage_read(LEGACY_SLOT_A_KEY, &a, sizeof(a)) && legacy_valid(&a);
    const bool valid_b = storage_read(LEGACY_SLOT_B_KEY, &b, sizeof(b)) && legacy_valid(&b);

    bool imported = false;
    if (valid_a || valid_b)
    {
        const LegacyConfigSlot *src = (valid_a && (!valid_b || a.header.counter >= b.header.counter)) ? &a : &b;
        // Bloques de la v5; el resto conserva los valores por defecto ya cargados.
        memcpy(current_config.customer, src->config.customer, sizeof(current_config.customer));
        memcpy(current_config.out, src->config.out, sizeof(current_config.out));
        memcpy(current_config.sensor, src->config.sensor, sizeof(current_config.sensor));
        for (size_t i = 0; i < SECTION_COUNT; i++)
        {
            saved_valid[i] = false; // forzar la escritura de todas las secciones
            status[i] = SECTION_MIGRATED;
        }
        imported = save_changed();
        Console_Print(imported ? MSG_LOG : MSG_ERR, "Config: legacy v%u %s",
                      static_cast<unsigned>(LEGACY_CONFIG_VERSION), imported ? "imported" : "import failed");
    }
    else
    {
        Console_Print(MSG_LOG, "Config: legacy slots not importable, discarded");
    }

    // Borrar las claves antiguas solo si ya no hacen falta.
    if (imported || !(valid_a || valid_b))
    {
        storage_remove(LEGACY_SLOT_A_KEY);
        storage_remove(LEGACY_SLOT_B_KEY);
    }
    return imported;
}

//------------------------------------------------------------
// API
//------------------------------------------------------------

bool persistence_init(void)
{
    Console_Print(MSG_DBG, "Storage init:");
    const bool storage_ok = storage_init();
    config_dirty = false;
    machine_config_set_defaults(&current_config);

    if (!storage_ok)
    {
        Console_Print(MSG_ERR, "NVS init failed: using defaults (RAM only)");
        for (size_t i = 0; i < SECTION_COUNT; i++)
        {
            saved_valid[i] = false;
            status[i] = SECTION_DEFAULTS;
        }
        return false;
    }

    if (!legacy_import())
    {
        for (size_t i = 0; i < SECTION_COUNT; i++)
            load_section(i);
        save_changed(); // secciones nuevas, dañadas o redimensionadas
    }

    for (const char *key : OBSOLETE_KEYS)
    {
        if (storage_size(key) > 0)
        {
            storage_remove(key);
            Console_Print(MSG_LOG, "Config %s: obsolete, removed", key);
        }
    }

    Persistence_PrintLayout();
    return true;
}

const MachineConfig *machine_config_get(void)
{
    return &current_config;
}

MachineConfig *machine_config_edit(void)
{
    return &current_config;
}

void machine_config_mark_dirty(void)
{
    config_dirty = true;
}

bool machine_config_save(void)
{
    if (!config_dirty)
        return true;

    const bool ok = save_changed();
    if (ok)
        config_dirty = false;
    return ok;
}

bool persistence_reset(const char *key)
{
    bool found = false;
    bool ok = true;
    for (size_t i = 0; i < SECTION_COUNT; i++)
    {
        if (key && strcmp(SECTIONS[i].key, key) != 0)
            continue;
        found = true;
        SECTIONS[i].defaults(&current_config);
        status[i] = SECTION_DEFAULTS;
        if (!write_section(i)) // se escribe aunque coincida con lo guardado
            ok = false;
    }
    if (!found)
    {
        Console_Print(MSG_ERR, "Config: unknown section %s", key);
        return false;
    }
    Console_Print(MSG_LOG, "Config %s: factory defaults", key ? key : "all");
    return ok;
}

size_t persistence_section_count(void)
{
    return SECTION_COUNT;
}

const char *persistence_section_key(size_t index)
{
    return index < SECTION_COUNT ? SECTIONS[index].key : "?";
}

SectionStatus persistence_section_status(size_t index)
{
    return index < SECTION_COUNT ? status[index] : SECTION_DEFAULTS;
}

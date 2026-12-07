// Pruebas de la configuración persistente por secciones, sobre una NVS simulada.
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <string>

#include "support/test_checks.h"
#include "support/fake_storage.h"
#include "config/machine_config.h"
#include "lib/crc32/crc32.h"
#include "lib/utils/utils.h"
#include "modules/console/console.h"
#include "modules/persistence/legacy_config.h"
#include "modules/persistence/persistence.h"

static unsigned checks = 0;
static unsigned failures = 0;
static unsigned console_errors = 0;

void check(bool condition, const char *description)
{
    ++checks;
    if (!condition)
    {
        ++failures;
        printf("FAIL: %s\n", description);
    }
}

void Console_Print(MessageType type, const char *, ...)
{
    if (type == MSG_ERR)
        ++console_errors;
}

// Dobles requeridos por support/test_checks.h (no se usan aquí).
void reset_console_capture() { console_errors = 0; }
unsigned console_error_count() { return console_errors; }

// Formato de una sección tal como lo escribe persistence.cpp.
struct SectionHeader
{
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    uint32_t crc;
};
static const uint32_t SECTION_MAGIC = 0x43465331;

static void put_section(const char *key, uint16_t version, const void *data, size_t size)
{
    SectionHeader h;
    h.magic = SECTION_MAGIC;
    h.version = version;
    h.size = static_cast<uint16_t>(size);
    h.crc = crc32_compute(static_cast<const uint8_t *>(data), size);
    std::string bytes(reinterpret_cast<const char *>(&h), sizeof(h));
    bytes.append(static_cast<const char *>(data), size);
    fake_storage_put(key, bytes.data(), bytes.size());
}

static SectionStatus status_of(const char *key)
{
    for (size_t i = 0; i < persistence_section_count(); i++)
        if (strcmp(persistence_section_key(i), key) == 0)
            return persistence_section_status(i);
    return SECTION_DEFAULTS;
}

static const char *const KEYS[] = {"cust", "out", "sens", "cons", "splash", "rcp0", "rcp1", "rcp2", "rcp3", "wifi", "cnt", "smp", "scl", "pkg", "blk"};

static unsigned total_writes()
{
    unsigned n = 0;
    for (const char *k : KEYS)
        n += fake_storage_writes(k);
    return n;
}

static void test_first_boot_and_reload()
{
    fake_storage_reset();
    check(persistence_init(), "NVS vacía: arranque correcto");
    const MachineConfig *cfg = machine_config_get();
    check(strcmp(cfg->customer[0], "--") == 0 && cfg->out[0].duty == 50 && cfg->out[1].time_ms == 1000 &&
              cfg->sensor[2].high == SENSOR_TABLE[2].default_high,
          "valores por defecto en todas las secciones");
    bool all_written = true;
    for (const char *k : KEYS)
        all_written = all_written && fake_storage_has(k) && fake_storage_writes(k) == 1 &&
                      status_of(k) == SECTION_DEFAULTS;
    check(all_written, "cada sección se escribe una vez con sus valores por defecto");

    const unsigned before = total_writes();
    check(persistence_init(), "segundo arranque");
    bool all_loaded = true;
    for (const char *k : KEYS)
        all_loaded = all_loaded && status_of(k) == SECTION_LOADED;
    check(all_loaded && total_writes() == before, "segundo arranque: todo leído, nada escrito");
}

static void test_save_only_changed()
{
    fake_storage_reset();
    persistence_init();
    const unsigned before = total_writes();

    check(machine_config_save() && total_writes() == before, "sin cambios marcados no se escribe");
    machine_config_mark_dirty();
    check(machine_config_save() && total_writes() == before, "marcado pero sin cambios reales: no se escribe");

    machine_config_edit()->out[0].duty = 70;
    machine_config_mark_dirty();
    check(machine_config_save(), "guardar un LED");
    check(fake_storage_writes("out") == 2 && total_writes() == before + 1, "solo se reescribe la sección out");

    persistence_init();
    check(machine_config_get()->out[0].duty == 70 && status_of("out") == SECTION_LOADED,
          "el cambio sobrevive al reinicio");
}

static void test_isolated_damage()
{
    fake_storage_reset();
    persistence_init();
    machine_config_edit()->out[1].time_ms = 4321;
    machine_config_edit()->sensor[2].high = 2500;
    utils_strcopy_safe(machine_config_edit()->customer[3], "Linea A", sizeof(MachineConfig::customer[3]));
    machine_config_mark_dirty();
    machine_config_save();

    // Dañar un byte de datos de la sección sens
    std::vector<uint8_t> &sens = fake_storage_blob("sens");
    sens[sizeof(SectionHeader)] ^= 0xFF;
    console_errors = 0;
    persistence_init();
    const MachineConfig *cfg = machine_config_get();
    check(status_of("sens") == SECTION_DEFAULTS && cfg->sensor[2].high == SENSOR_TABLE[2].default_high &&
              console_errors == 1,
          "sección sens dañada: solo ella vuelve a los valores por defecto");
    check(cfg->out[1].time_ms == 4321 && strcmp(cfg->customer[3], "Linea A") == 0 &&
              status_of("out") == SECTION_LOADED && status_of("cust") == SECTION_LOADED,
          "las demás secciones se conservan");
    // 1 al arrancar + 1 al guardar el umbral + 1 al repararla
    check(fake_storage_writes("sens") == 3, "la sección dañada se reescribe");

    // Bloque truncado
    fake_storage_blob("cust").resize(5);
    persistence_init();
    check(status_of("cust") == SECTION_DEFAULTS && strcmp(machine_config_get()->customer[3], "--") == 0,
          "bloque truncado: valores por defecto");
}

static void test_version_and_resize()
{
    fake_storage_reset();
    persistence_init();

    // Otra versión de la sección sens: solo ella a valores por defecto
    MachineConfig custom;
    machine_config_set_defaults(&custom);
    custom.sensor[2].low = 11;
    put_section("sens", CONFIG_VER_SENSOR + 1, custom.sensor, sizeof(custom.sensor));
    machine_config_edit()->out[0].duty = 33;
    machine_config_mark_dirty();
    machine_config_save();
    persistence_init();
    check(status_of("sens") == SECTION_DEFAULTS && machine_config_get()->sensor[2].low == SENSOR_TABLE[2].default_low,
          "otra versión de sens: valores por defecto");
    check(machine_config_get()->out[0].duty == 33, "otra sección intacta");

    // Tabla de actuadores más corta en la NVS (una fila): se conserva esa fila
    OutputConfig one_row = {1234, 7};
    put_section("out", CONFIG_VER_OUTPUT, &one_row, sizeof(one_row));
    persistence_init();
    const MachineConfig *cfg = machine_config_get();
    check(status_of("out") == SECTION_RESIZED && cfg->out[0].time_ms == 1234 && cfg->out[0].duty == 7,
          "fila existente conservada al crecer la tabla");
    check(cfg->out[1].time_ms == 1000 && cfg->out[1].duty == 50, "fila nueva con valores por defecto");
    persistence_init();
    check(status_of("out") == SECTION_LOADED && machine_config_get()->out[0].time_ms == 1234,
          "tras redimensionar se guarda con el tamaño nuevo");

    // Tabla más larga en la NVS (una fila de más): se conservan las que caben
    OutputConfig three_rows[3] = {{100, 1}, {200, 2}, {300, 3}};
    put_section("out", CONFIG_VER_OUTPUT, three_rows, sizeof(three_rows));
    persistence_init();
    cfg = machine_config_get();
    check(status_of("out") == SECTION_RESIZED && cfg->out[0].time_ms == 100 && cfg->out[1].duty == 2,
          "al quitar filas se conservan las que siguen existiendo");
}

static void put_legacy(const char *key, uint32_t counter, const char *text, bool valid_crc)
{
    LegacyConfigSlot slot;
    memset(&slot, 0, sizeof(slot));
    MachineConfig defaults;
    machine_config_set_defaults(&defaults);
    memcpy(slot.config.customer, defaults.customer, sizeof(slot.config.customer));
    // slot.config.led: LEDs eliminados, se ignoran al importar
    memcpy(slot.config.out, defaults.out, sizeof(slot.config.out));
    memcpy(slot.config.sensor, defaults.sensor, sizeof(slot.config.sensor));
    // slot.config.motor: motores eliminados, se ignoran al importar
    utils_strcopy_safe(slot.config.customer[0], text, sizeof(slot.config.customer[0]));
    slot.config.sensor[3].low = 7777;
    slot.header.magic = LEGACY_CONFIG_MAGIC;
    slot.header.version = LEGACY_CONFIG_VERSION;
    slot.header.size = sizeof(LegacyMachineConfigV5);
    slot.header.counter = counter;
    slot.crc = crc32_compute(reinterpret_cast<const uint8_t *>(&slot.config), sizeof(LegacyMachineConfigV5));
    if (!valid_crc)
        slot.crc ^= 1;
    fake_storage_put(key, &slot, sizeof(slot));
}

static void test_legacy_import()
{
    fake_storage_reset();
    put_legacy(LEGACY_SLOT_A_KEY, 1, "OLD", true);
    put_legacy(LEGACY_SLOT_B_KEY, 2, "NEWER", true);
    check(persistence_init(), "arranque con formato anterior");
    const MachineConfig *cfg = machine_config_get();
    check(strcmp(cfg->customer[0], "NEWER") == 0 && cfg->sensor[3].low == 7777,
          "se importa la copia más reciente (mayor contador)");
    check(cfg->console.level == CONSOLE_DEFAULT_LEVEL && cfg->splash.time_ms == 2000 &&
              strcmp(cfg->splash.line1, "Firmware V100") == 0,
          "las secciones posteriores a la v5 toman valores por defecto");
    bool migrated = true;
    for (const char *k : KEYS)
        migrated = migrated && fake_storage_has(k) && status_of(k) == SECTION_MIGRATED;
    check(migrated, "todas las secciones escritas como migradas");
    check(!fake_storage_has(LEGACY_SLOT_A_KEY) && !fake_storage_has(LEGACY_SLOT_B_KEY),
          "las claves antiguas se borran");
    persistence_init();
    check(strcmp(machine_config_get()->customer[0], "NEWER") == 0 && status_of("cust") == SECTION_LOADED,
          "tras migrar, el siguiente arranque lee las secciones");

    // Copia B dañada: se usa A
    fake_storage_reset();
    put_legacy(LEGACY_SLOT_A_KEY, 5, "ONLY_A", true);
    put_legacy(LEGACY_SLOT_B_KEY, 9, "BROKEN", false);
    persistence_init();
    check(strcmp(machine_config_get()->customer[0], "ONLY_A") == 0, "copia dañada ignorada");

    // Ninguna copia válida: se descartan y se usan valores por defecto
    fake_storage_reset();
    put_legacy(LEGACY_SLOT_A_KEY, 1, "BAD", false);
    persistence_init();
    check(strcmp(machine_config_get()->customer[0], "--") == 0 && !fake_storage_has(LEGACY_SLOT_A_KEY) &&
              status_of("cust") == SECTION_DEFAULTS,
          "formato anterior inválido: descartado, valores por defecto");

    // Fallo de escritura durante la migración: se conservan las claves antiguas
    fake_storage_reset();
    put_legacy(LEGACY_SLOT_A_KEY, 1, "KEEP", true);
    fake_storage_fail_writes(true);
    persistence_init();
    check(fake_storage_has(LEGACY_SLOT_A_KEY), "migración fallida: no se borra el formato anterior");
    fake_storage_fail_writes(false);
    persistence_init();
    check(strcmp(machine_config_get()->customer[0], "KEEP") == 0 && !fake_storage_has(LEGACY_SLOT_A_KEY),
          "el siguiente arranque completa la migración");
}

static void test_factory_reset()
{
    fake_storage_reset();
    persistence_init();
    machine_config_edit()->sensor[2].high = 2500;
    machine_config_edit()->console.level = 0;
    machine_config_mark_dirty();
    machine_config_save();
    const unsigned sens_writes = fake_storage_writes("sens");
    const unsigned cons_writes = fake_storage_writes("cons");

    check(persistence_reset("sens"), "reset de una sección");
    check(machine_config_get()->sensor[2].high == SENSOR_TABLE[2].default_high &&
              machine_config_get()->console.level == 0 && fake_storage_writes("sens") == sens_writes + 1 &&
              fake_storage_writes("cons") == cons_writes,
          "solo esa sección vuelve a los valores por defecto y se escribe");
    persistence_init();
    check(machine_config_get()->sensor[2].high == SENSOR_TABLE[2].default_high &&
              machine_config_get()->console.level == 0,
          "el reset queda guardado");

    check(persistence_reset(nullptr), "reset de todas las secciones");
    persistence_init();
    check(machine_config_get()->console.level == CONSOLE_DEFAULT_LEVEL, "todas vuelven a los valores por defecto");

    // Se escribe aunque ya tenga los valores por defecto (repara la NVS)
    const unsigned splash_writes = fake_storage_writes("splash");
    persistence_reset("splash");
    check(fake_storage_writes("splash") == splash_writes + 1, "se escribe aunque no haya cambios");

    reset_console_capture();
    check(!persistence_reset("nope") && console_error_count() == 1, "sección desconocida");
    fake_storage_fail_writes(true);
    check(!persistence_reset("out"), "escritura fallida: devuelve false");
    fake_storage_fail_writes(false);
}

static void test_recipe_sections()
{
    fake_storage_reset();
    persistence_init();
    check(machine_config_get()->recipe[2].count == 0 && machine_config_get()->recipe[2].cycles == 1,
          "recetas vacías por defecto");
    RecipeConfig &r = machine_config_edit()->recipe[2];
    r.count = 1;
    snprintf(r.steps[0], sizeof(r.steps[0]), "%s", "SET OUT 0 STATE 1");
    const unsigned before = total_writes();
    machine_config_mark_dirty();
    machine_config_save();
    check(total_writes() == before + 1 && fake_storage_writes("rcp2") == 2, "solo se escribe la receta cambiada");
    persistence_init();
    check(machine_config_get()->recipe[2].count == 1 &&
              strcmp(machine_config_get()->recipe[2].steps[0], "SET OUT 0 STATE 1") == 0,
          "la receta se recupera al arrancar");
    check(persistence_reset("rcp2") && machine_config_get()->recipe[2].count == 0, "reset de una receta");
}

static void test_obsolete_keys()
{
    fake_storage_reset();
    const char old_section[] = "datos de la seccion led antigua";
    fake_storage_put("led", old_section, sizeof(old_section));
    persistence_init();
    check(!fake_storage_has("led"), "la clave de una sección eliminada se borra al arrancar");

    // Sección de los motores, eliminada en la balanza: se borra al arrancar
    const uint8_t old_motor[4] = {1, 2, 3, 4};
    fake_storage_put("motor", old_motor, sizeof(old_motor));
    persistence_init();
    check(!fake_storage_has("motor"), "la clave motor de una NVS antigua se borra al arrancar");
}

static void test_storage_failures()
{
    fake_storage_reset();
    fake_storage_set_available(false);
    check(!persistence_init(), "sin NVS: persistence_init devuelve false");
    check(machine_config_get()->sensor[2].high == SENSOR_TABLE[2].default_high, "sin NVS: valores por defecto en RAM");
    machine_config_edit()->out[0].duty = 10;
    machine_config_mark_dirty();
    check(!machine_config_save(), "sin NVS: guardar falla");

    fake_storage_reset();
    persistence_init();
    fake_storage_fail_writes(true);
    machine_config_edit()->out[0].duty = 20;
    machine_config_mark_dirty();
    check(!machine_config_save(), "escritura fallida: guardar devuelve false");
    fake_storage_fail_writes(false);
    check(machine_config_save() && fake_storage_writes("out") == 2,
          "el cambio queda pendiente y se guarda en el siguiente intento");
}

int main(int, char **)
{
    test_first_boot_and_reload();
    test_save_only_changed();
    test_isolated_damage();
    test_version_and_resize();
    test_legacy_import();
    test_factory_reset();
    test_recipe_sections();
    test_obsolete_keys();
    test_storage_failures();
    printf("%u comprobaciones, %u fallos (persistence)\n", checks, failures);
    return failures || checks == 0 ? 1 : 0;
}

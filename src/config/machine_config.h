#pragma once

#include <stdint.h>
#include "config/actuators.h"
#include "config/sensors.h"

// La configuración se guarda por secciones, una clave de NVS cada una
// (ver modules/persistence). Cada sección tiene su propia versión:
// incrementar SOLO la de la sección cuyo formato cambie (tipo o significado
// de un campo). Añadir o quitar filas al final de una tabla no requiere
// cambiar la versión: se conservan las filas existentes.
#define CONFIG_VER_CUSTOM 1
#define CONFIG_VER_OUTPUT 1
#define CONFIG_VER_SENSOR 1
#define CONFIG_VER_CONSOLE 1
#define CONFIG_VER_SPLASH 1
#define CONFIG_VER_RECIPE 1
#define CONFIG_VER_WIFI 1
#define CONFIG_VER_COUNTER 1
#define CONFIG_VER_SAMPLE 2 // v2: márgenes de las preguntas del muestreo
#define CONFIG_VER_SCALE 2 // v2: cal_id
#define CONFIG_VER_PACK 1
#define CONFIG_VER_BULK 1
#define CONFIG_VER_POWER 1

#define CONFIG_CUSTOM_SLOTS 10
#define CONFIG_CUSTOM_LEN 17 // 16 caracteres + terminador
#define CONFIG_OUTPUT_COUNT ACTUATOR_COUNT
#define CONFIG_SENSOR_COUNT SENSOR_COUNT
#define CONFIG_SPLASH_TEXT_LEN 21 // 20 caracteres (ancho de la LCD) + terminador
#define CONFIG_RECIPE_COUNT 4
#define CONFIG_RECIPE_STEPS 24
#define CONFIG_RECIPE_STEP_LEN 41 // 40 caracteres + terminador
#define CONFIG_WIFI_SSID_LEN 33   // 32 caracteres (estándar WiFi) + terminador
#define CONFIG_WIFI_PASS_LEN 41   // 40 caracteres (límite de texto de un comando)
#define CONFIG_COUNTER_COUNT 4
#define CONFIG_CONSOLE_PASS_LEN 33 // 32 caracteres + terminador

typedef char custom_type[CONFIG_CUSTOM_LEN];

// Parámetros de arranque de un actuador.
typedef struct
{
    uint16_t time_ms; // periodo de parpadeo (0..60000)
    uint8_t duty;     // porcentaje encendido o nivel PWM (0..100)
} OutputConfig;

// Umbrales de un sensor analógico (sin uso en los digitales).
typedef struct
{
    int32_t low;
    int32_t high;
} SensorConfig;

// Consola.
typedef struct
{
    uint8_t level; // ConsoleLevel
    char net_pass[CONFIG_CONSOLE_PASS_LEN]; // consola por red; "" = desactivada (sin cifrar)
} ConsoleConfig;

// Pantalla inicial de la LCD.
typedef struct
{
    char line1[CONFIG_SPLASH_TEXT_LEN];
    char line2[CONFIG_SPLASH_TEXT_LEN];
    uint16_t time_ms; // 0 = sin pantalla inicial
} SplashConfig;

// Receta: pasos de texto (comandos de consola o WAIT ...) y ciclos por ejecución.
typedef struct
{
    uint8_t count;   // pasos en uso
    uint16_t cycles; // 0 = sin fin
    char steps[CONFIG_RECIPE_STEPS][CONFIG_RECIPE_STEP_LEN];
} RecipeConfig;

// Redes WiFi conocidas (hasta CONFIG_WIFI_NETWORKS); se conecta a la de mejor
// señal. Las claves se guardan en la NVS sin cifrar.
#define CONFIG_WIFI_NETWORKS 4
typedef struct
{
    char ssid[CONFIG_WIFI_SSID_LEN]; // "" = sin red
    char pass[CONFIG_WIFI_PASS_LEN]; // "" = red abierta
} WifiNetwork;

// La red 0 va primero y con el formato de la versión 1 (una sola red): al
// ampliar la sección se conserva la red ya guardada.
typedef struct
{
    char ssid[CONFIG_WIFI_SSID_LEN];
    char pass[CONFIG_WIFI_PASS_LEN];
    uint8_t autostart;                            // 1 = conectar al arrancar
    WifiNetwork more[CONFIG_WIFI_NETWORKS - 1];   // redes 1..3
} WifiConfig;

// SSID y clave de la red `i` (0..CONFIG_WIFI_NETWORKS-1).
inline char *wifi_config_ssid(WifiConfig &w, uint8_t i) { return i == 0 ? w.ssid : w.more[i - 1].ssid; }
inline char *wifi_config_pass(WifiConfig &w, uint8_t i) { return i == 0 ? w.pass : w.more[i - 1].pass; }
inline const char *wifi_config_ssid(const WifiConfig &w, uint8_t i) { return i == 0 ? w.ssid : w.more[i - 1].ssid; }
inline const char *wifi_config_pass(const WifiConfig &w, uint8_t i) { return i == 0 ? w.pass : w.more[i - 1].pass; }

// Contadores: solo la entrada asignada (la cuenta no se guarda).
typedef struct
{
    int8_t input[CONFIG_COUNTER_COUNT]; // sensor, o -1 = ninguna
} CounterConfig;

// Muestreo y conteo por peso (balanza).
typedef struct
{
    uint16_t target;         // cantidad objetivo del paquete
    uint32_t risk_short_ppm; // riesgo_corto en partes por millón (1000 = 1/1000)
    uint32_t risk_over_ppm;  // riesgo_regalo en partes por millón
    uint16_t bag_sd_cg;      // variación del peso de las bolsas, en centésimas de gramo
    uint16_t piece_lo_pct;   // pieza aceptada entre piece_lo_pct y piece_hi_pct
    uint16_t piece_hi_pct;   //   (en % de la mediana de las piezas)
    uint16_t double_hi_pct;  // probable doble: de piece_hi_pct a double_hi_pct
} SampleConfig;

// Calibración de la balanza (célula de carga + HX711).
typedef struct
{
    float counts_per_g; // factor: cuentas del ADC por gramo (negativo si la célula va al revés)
    float zero_counts;  // cuentas con la bandeja vacía
    uint16_t cal_mass_g; // última masa de calibración
    uint8_t calibrated;  // 0 = factor por defecto, sin calibrar
    uint16_t cal_id;     // sube con cada calibración (CAL o FACTOR); va en el registro de campo
} ScaleConfig;

// Conteo de paquetes: verificación manual al azar (docs/estrategia.md, 6.4).
typedef struct
{
    uint16_t verify_every; // 1 de cada N paquetes (0 = sin verificación)
    uint16_t boost_every;  // tras un fallo, 1 de cada N...
    uint16_t boost_span;   // ...durante estos paquetes
    uint16_t last_lot;     // último número de lote guardado (el siguiente propone +1)
} PackConfig;

// Conteo a granel de piezas pequeñas (docs/estrategia.md, 5.2).
typedef struct
{
    uint16_t sample_pieces; // piezas de la muestra en bloque (valor inicial del encoder)
    uint16_t cv_permil;     // CV supuesto de las piezas, en décimas de %
    uint16_t noise_mg;      // ruido de una lectura estable de la balanza, en mg
    uint32_t target;        // cantidad objetivo (0 = sin objetivo)
} BulkConfig;

// Energía: apagado automático tras un tiempo sin uso.
#define POWER_AUTO_OFF_MAX_MIN 240
typedef struct
{
    uint16_t auto_off_min; // minutos sin uso (0 = sin apagado automático)
} PowerConfig;

typedef struct
{
    custom_type customer[CONFIG_CUSTOM_SLOTS]; // textos libres (SAVE CUSTOM <id> "texto")
    OutputConfig out[CONFIG_OUTPUT_COUNT];     // valores con los que arranca cada actuador
    SensorConfig sensor[CONFIG_SENSOR_COUNT];  // umbrales de cada sensor analógico
    ConsoleConfig console;                     // nivel de mensajes
    SplashConfig splash;                       // pantalla inicial
    RecipeConfig recipe[CONFIG_RECIPE_COUNT];  // recetas (una sección de NVS cada una)
    WifiConfig wifi;                           // red WiFi
    CounterConfig counter;                     // entradas de los contadores
    SampleConfig sample;                       // objetivo y riesgos del conteo por peso
    ScaleConfig scale;                         // calibración de la balanza
    PackConfig pack;                           // verificación del conteo de paquetes
    BulkConfig bulk;                           // conteo a granel
    PowerConfig power;                         // apagado automático
} MachineConfig;

// Valores por defecto de toda la configuración o de una sección.
void machine_config_set_defaults(MachineConfig *cfg);
void config_defaults_custom(MachineConfig *cfg);
void config_defaults_output(MachineConfig *cfg);
void config_defaults_sensor(MachineConfig *cfg);
void config_defaults_console(MachineConfig *cfg);
void config_defaults_splash(MachineConfig *cfg);
void config_defaults_recipe(MachineConfig *cfg, uint8_t index); // una receta vacía
void config_defaults_wifi(MachineConfig *cfg);
void config_defaults_counter(MachineConfig *cfg);
void config_defaults_sample(MachineConfig *cfg);
void config_defaults_scale(MachineConfig *cfg);
void config_defaults_pack(MachineConfig *cfg);
void config_defaults_bulk(MachineConfig *cfg);
void config_defaults_power(MachineConfig *cfg);

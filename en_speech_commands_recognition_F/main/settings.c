#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"

static const char *TAG = "settings";

#define NVS_NS        "perpetro"
#define NVS_KEY       "cfg"
#define CFG_MAGIC     0x50505831u /* "PPX1" */
#define CFG_VERSION   2

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    settings_t cfg;
} stored_cfg_t;

settings_t g_cfg;

void settings_defaults(settings_t *s)
{
    memset(s, 0, sizeof(*s));
    for (int i = 0; i < LEG_COUNT; i++) {
        // Same mapping as the original firmware: 500 us = 0 deg, 2500 us = 180 deg -> 1500 us = 90 deg
        s->center_us[i] = 1500.0f;
        s->us_per_deg[i] = 2000.0f / 180.0f;
        // Stay 5 deg away from the extremes so the MG90S never stalls against its end stop
        s->min_deg[i] = 5.0f;
        s->max_deg[i] = 175.0f;
    }
    s->careful_dps = 90.0f;
    s->settle_ms = 300;
    s->idle_detach_ms = 1500;

    s->gait_type = GAIT_CRAWL;
    s->gait_dir = 1;
    s->gait_freq_hz = 1.0f;
    s->gait_amp = 1.0f;
    s->walk_cycles = 8;
    s->turn_cycles = 5;

    s->mic_gain = 1.0f;
    s->wake_aggressive = 1;
    s->mn_threshold = 0.0f;
    s->min_prob = 0.0f;
    s->stop_min_prob = 0.0f;
    s->listen_ms = 8000;
    s->wake_ack = 1;
}

/* ------------------------------------------------------------------ */
/* Key table for `set` / `cfg`                                          */
/* ------------------------------------------------------------------ */
typedef enum { T_F32, T_U8, T_I8, T_U16 } vtype_t;

typedef struct {
    const char *key;
    vtype_t type;
    size_t offset;
    float min, max;
    const char *help;
} key_desc_t;

#define F(field) offsetof(settings_t, field)
static const key_desc_t KEYS[] = {
    {"center_fl", T_F32, F(center_us[LEG_FL]), 900, 2100, "pulse (us) for FL straight down"},
    {"center_fr", T_F32, F(center_us[LEG_FR]), 900, 2100, "pulse (us) for FR straight down"},
    {"center_bl", T_F32, F(center_us[LEG_BL]), 900, 2100, "pulse (us) for BL straight down"},
    {"center_br", T_F32, F(center_us[LEG_BR]), 900, 2100, "pulse (us) for BR straight down"},
    {"uspd_fl", T_F32, F(us_per_deg[LEG_FL]), 7, 15, "us per degree FL"},
    {"uspd_fr", T_F32, F(us_per_deg[LEG_FR]), 7, 15, "us per degree FR"},
    {"uspd_bl", T_F32, F(us_per_deg[LEG_BL]), 7, 15, "us per degree BL"},
    {"uspd_br", T_F32, F(us_per_deg[LEG_BR]), 7, 15, "us per degree BR"},
    {"min_fl", T_F32, F(min_deg[LEG_FL]), 0, 90, "soft lower limit FL (deg)"},
    {"min_fr", T_F32, F(min_deg[LEG_FR]), 0, 90, "soft lower limit FR (deg)"},
    {"min_bl", T_F32, F(min_deg[LEG_BL]), 0, 90, "soft lower limit BL (deg)"},
    {"min_br", T_F32, F(min_deg[LEG_BR]), 0, 90, "soft lower limit BR (deg)"},
    {"max_fl", T_F32, F(max_deg[LEG_FL]), 90, 180, "soft upper limit FL (deg)"},
    {"max_fr", T_F32, F(max_deg[LEG_FR]), 90, 180, "soft upper limit FR (deg)"},
    {"max_bl", T_F32, F(max_deg[LEG_BL]), 90, 180, "soft upper limit BL (deg)"},
    {"max_br", T_F32, F(max_deg[LEG_BR]), 90, 180, "soft upper limit BR (deg)"},
    {"careful_dps", T_F32, F(careful_dps), 20, 400, "max speed of safe transitions (deg/s)"},
    {"settle_ms", T_U16, F(settle_ms), 0, 3000, "pause after each command"},
    {"idle_detach_ms", T_U16, F(idle_detach_ms), 0, 60000, "release torque when idle lying down (0 = always hold)"},
    {"gait_type", T_U8, F(gait_type), 0, 1, "0 = crawl (original), 1 = trot (diagonal)"},
    {"gait_dir", T_I8, F(gait_dir), -1, 1, "+1/-1, flip if walk goes backwards"},
    {"gait_freq", T_F32, F(gait_freq_hz), 0.3f, 3.0f, "gait cycles per second"},
    {"gait_amp", T_F32, F(gait_amp), 0.2f, 1.5f, "gait amplitude scale"},
    {"walk_cycles", T_U8, F(walk_cycles), 1, 40, "cycles for walk / walk back"},
    {"turn_cycles", T_U8, F(turn_cycles), 1, 40, "cycles for turn left / right"},
    {"mic_gain", T_F32, F(mic_gain), 0.1f, 10.0f, "AFE linear gain (reboot)"},
    {"wake_aggr", T_U8, F(wake_aggressive), 0, 1, "1 = more sensitive wake word (reboot)"},
    {"mn_thr", T_F32, F(mn_threshold), 0, 1, "MultiNet threshold, 0 = default (reboot)"},
    {"min_prob", T_F32, F(min_prob), 0, 1, "reject commands below this probability"},
    {"stop_prob", T_F32, F(stop_min_prob), 0, 1, "min probability for 'stop' while moving"},
    {"listen_ms", T_U16, F(listen_ms), 2000, 30000, "listening window after wake / action"},
    {"wake_ack", T_U8, F(wake_ack), 0, 2, "on wake word: 0 none, 1 left paw, 2 nod"},
};
#undef F
#define NKEYS (sizeof(KEYS) / sizeof(KEYS[0]))

static float get_val(const key_desc_t *k)
{
    const uint8_t *base = (const uint8_t *)&g_cfg + k->offset;
    switch (k->type) {
    case T_F32: return *(const float *)base;
    case T_U8:  return *(const uint8_t *)base;
    case T_I8:  return *(const int8_t *)base;
    case T_U16: return *(const uint16_t *)base;
    }
    return 0;
}

esp_err_t settings_set(const char *key, const char *value)
{
    for (size_t i = 0; i < NKEYS; i++) {
        const key_desc_t *k = &KEYS[i];
        if (strcmp(k->key, key) != 0) {
            continue;
        }
        char *end = NULL;
        float v = strtof(value, &end);
        if (end == value || v < k->min || v > k->max) {
            return ESP_ERR_INVALID_ARG;
        }
        uint8_t *base = (uint8_t *)&g_cfg + k->offset;
        switch (k->type) {
        case T_F32: *(float *)base = v; break;
        case T_U8:  *(uint8_t *)base = (uint8_t)v; break;
        case T_I8:  *(int8_t *)base = (int8_t)(v < 0 ? -1 : 1); break;
        case T_U16: *(uint16_t *)base = (uint16_t)v; break;
        }
        return ESP_OK;
    }
    return ESP_ERR_NOT_FOUND;
}

void settings_print(void)
{
    for (size_t i = 0; i < NKEYS; i++) {
        const key_desc_t *k = &KEYS[i];
        if (k->type == T_F32) {
            printf("  %-15s = %8.2f   [%g..%g] %s\n", k->key, get_val(k), k->min, k->max, k->help);
        } else {
            printf("  %-15s = %8d   [%g..%g] %s\n", k->key, (int)get_val(k), k->min, k->max, k->help);
        }
    }
}

esp_err_t settings_save(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        return err;
    }
    stored_cfg_t st = {.magic = CFG_MAGIC, .version = CFG_VERSION, .size = sizeof(settings_t), .cfg = g_cfg};
    err = nvs_set_blob(h, NVS_KEY, &st, sizeof(st));
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err;
}

esp_err_t settings_init(void)
{
    settings_defaults(&g_cfg);

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS init failed (%s), using defaults", esp_err_to_name(err));
        return err;
    }

    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) != ESP_OK) {
        ESP_LOGI(TAG, "no stored settings, using defaults");
        return ESP_OK;
    }
    stored_cfg_t st;
    size_t len = sizeof(st);
    err = nvs_get_blob(h, NVS_KEY, &st, &len);
    nvs_close(h);
    if (err == ESP_OK && len == sizeof(st) && st.magic == CFG_MAGIC && st.version == CFG_VERSION &&
            st.size == sizeof(settings_t)) {
        g_cfg = st.cfg;
        ESP_LOGI(TAG, "settings loaded from NVS");
    } else {
        ESP_LOGW(TAG, "stored settings missing or from another version, using defaults");
    }
    return ESP_OK;
}

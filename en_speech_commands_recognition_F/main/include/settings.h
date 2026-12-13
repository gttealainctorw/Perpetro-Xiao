#pragma once
/*
 * PerPetro-XIAO — runtime settings, persisted in NVS.
 *
 * Every value here can be changed from the serial console (`set <key> <value>`, then `save`),
 * so calibration, gait and voice tuning never require recompiling.
 */
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#define LEG_COUNT 4

typedef enum {
    LEG_FL = 0, // front left
    LEG_FR,     // front right
    LEG_BL,     // back left
    LEG_BR,     // back right
} leg_t;

typedef enum {
    GAIT_CRAWL = 0, // front pair leads rear pair by 1/4 cycle (the original PerPetro walk, made continuous)
    GAIT_TROT  = 1, // diagonal pairs (FL+BR / FR+BL) in anti-phase
} gait_type_t;

typedef struct {
    /* --- Servo calibration (per leg) --- */
    float center_us[LEG_COUNT];  // pulse width that puts the leg straight down (logical 90 deg)
    float us_per_deg[LEG_COUNT]; // pulse width per degree
    float min_deg[LEG_COUNT];    // soft limits in logical degrees (keep away from the servo end stops)
    float max_deg[LEG_COUNT];

    /* --- Motion --- */
    float careful_dps;      // max speed (deg/s) for safe transitions between commands
    uint16_t settle_ms;     // pause after every command before another one is accepted
    uint16_t idle_detach_ms;// release servo torque after this idle time (0 = always hold)

    /* --- Gaits --- */
    uint8_t gait_type;      // gait_type_t
    int8_t gait_dir;        // +1 / -1: flip if "walk" goes backwards on your build
    float gait_freq_hz;     // steps per second
    float gait_amp;         // amplitude scale (1.0 = default)
    uint8_t walk_cycles;    // cycles for walk / walk back
    uint8_t turn_cycles;    // cycles for turn left / right

    /* --- Voice --- */
    float mic_gain;         // AFE linear gain (0.1 .. 10)
    uint8_t wake_aggressive;// 1 = more sensitive wake word (DET_MODE_95), 0 = normal (DET_MODE_90)
    float mn_threshold;     // MultiNet detection threshold (0 = model default)
    float min_prob;         // reject recognised commands below this probability
    float stop_min_prob;    // "stop" heard while moving must reach this probability
    uint16_t listen_ms;     // keep listening this long after wake word / last action
    uint8_t wake_ack;       // gesture when the wake word is heard: 0 none, 1 raise left paw, 2 nod
} settings_t;

extern settings_t g_cfg;

esp_err_t settings_init(void);   // nvs init + load (defaults if nothing stored)
esp_err_t settings_save(void);
void settings_defaults(settings_t *s);
void settings_print(void);
/* Set a scalar setting by name. Returns ESP_ERR_NOT_FOUND for unknown keys,
 * ESP_ERR_INVALID_ARG if the value is out of range. */
esp_err_t settings_set(const char *key, const char *value);

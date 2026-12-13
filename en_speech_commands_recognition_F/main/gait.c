/*
 * PerPetro-XIAO — continuous gaits (central pattern generator).
 *
 * Each leg follows   angle_i(t) = center_i + sign_i * A_i * env(t) * w(phase_i(t))
 * where w() is a smooth periodic wave (slow "stance" part, faster "swing" part, continuous
 * velocity everywhere), env() fades the amplitude in and out, and phase_i(t) runs forward
 * or backward per side:
 *   walk  : all legs forward          back  : all legs reversed
 *   left  : left side reversed        right : right side reversed
 *
 * Unlike chained point-to-point moves, the legs never stop in the middle of a cycle,
 * so the walk is smooth instead of stop-and-go.
 */
#include <math.h>
#include "esp_timer.h"
#include "esp_log.h"
#include "motion_internal.h"
#include "settings.h"

static const char *TAG = "gait";

typedef struct {
    const char *name;
    float center[LEG_COUNT];
    float amp[LEG_COUNT];
    float phase[LEG_COUNT]; // cycle offset of each leg
    float sign[LEG_COUNT];
    float duty;             // fraction of the cycle spent in the slow "stance" stroke
} gait_def_t;

static const gait_def_t GAITS[] = {
    [GAIT_CRAWL] = {
        // The original PerPetro walk (front pair leads, rear pair follows 1/4 cycle later,
        // front 70..130, rear 60..110), turned into one continuous motion.
        .name = "crawl",
        .center = {100, 100, 85, 85},
        .amp = {30, 30, 25, 25},
        .phase = {0.0f, 0.0f, -0.25f, -0.25f},
        .sign = {+1, +1, -1, -1},
        .duty = 0.5f,
    },
    [GAIT_TROT] = {
        // Diagonal pairs (FL+BR, FR+BL) in anti-phase: two feet always on the ground in a diagonal
        .name = "trot",
        .center = {90, 90, 90, 90},
        .amp = {22, 22, 22, 22},
        .phase = {0.0f, 0.5f, 0.5f, 0.0f},
        .sign = {+1, +1, +1, +1},
        .duty = 0.6f,
    },
};

/* Periodic wave in [-1, 1]: +1 -> -1 during the stance (duty), -1 -> +1 during the swing */
static float wave(float p, float duty)
{
    p -= floorf(p);
    if (p < duty) {
        return cosf((float)M_PI * p / duty);
    }
    return -cosf((float)M_PI * (p - duty) / (1.0f - duty));
}

static pose_t gait_pose(const gait_def_t *g, const float dir[LEG_COUNT], float cycles, float env)
{
    pose_t p;
    for (int i = 0; i < LEG_COUNT; i++) {
        float ph = dir[i] * cycles + g->phase[i];
        p.a[i] = g->center[i] + g->sign[i] * g->amp[i] * g_cfg.gait_amp * env * wave(ph, g->duty);
    }
    return p;
}

bool gait_run(cmd_t cmd)
{
    return gait_run_n(cmd, 0);
}

bool gait_run_n(cmd_t cmd, int cycles_override)
{
    const gait_def_t *g = &GAITS[g_cfg.gait_type <= GAIT_TROT ? g_cfg.gait_type : GAIT_CRAWL];
    const float d = (float)g_cfg.gait_dir;
    float dir[LEG_COUNT] = {d, d, d, d};
    int cycles = g_cfg.walk_cycles;
    switch (cmd) {
    case CMD_BACK:
        for (int i = 0; i < LEG_COUNT; i++) {
            dir[i] = -d;
        }
        break;
    case CMD_LEFT:  // left side backwards, right side forwards
        dir[LEG_FL] = dir[LEG_BL] = -d;
        cycles = g_cfg.turn_cycles;
        break;
    case CMD_RIGHT:
        dir[LEG_FR] = dir[LEG_BR] = -d;
        cycles = g_cfg.turn_cycles;
        break;
    default:
        break;
    }
    if (cycles_override > 0) {
        cycles = cycles_override;
    }

    const float freq = g_cfg.gait_freq_hz;
    const float total = (float)cycles / freq;
    const float ramp = fminf(0.6f / freq, total * 0.3f);
    ESP_LOGI(TAG, "%s %s: %d cycles @ %.2f Hz", g->name, cmd_name(cmd), cycles, freq);

    // Safe start: stand, then settle into the gait's neutral stance (amplitude 0)
    if (!mv_stand_safely() || !mv_careful(gait_pose(g, dir, 0.0f, 0.0f))) {
        return false;
    }

    const int64_t t0 = esp_timer_get_time();
    for (;;) {
        if (!mv_tick()) {
            return false;
        }
        float t = (float)(esp_timer_get_time() - t0) / 1e6f;
        if (t > total) {
            t = total;
        }
        float env = 1.0f;
        if (t < ramp) {
            env = ease_apply(EASE_MINJERK, t / ramp);
        } else if (t > total - ramp) {
            env = ease_apply(EASE_MINJERK, (total - t) / ramp);
        }
        pose_t p = gait_pose(g, dir, t * freq, env);
        mv_write(&p);
        if (t >= total) {
            break;
        }
    }
    return mv_careful(POSE_STAND);
}

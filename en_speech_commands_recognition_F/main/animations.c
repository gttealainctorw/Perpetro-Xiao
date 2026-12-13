/*
 * PerPetro-XIAO — animations.
 *
 * Angles are logical degrees {FL, FR, BL, BR}: 90 = straight down, > 90 = foot forward,
 * < 90 = foot backward (same for all four legs; servo mirroring is handled in servo_hal.c).
 *
 * Every animation:
 *   1. starts with mv_stand_safely(): posture-aware, speed-limited return to stand,
 *   2. uses minimum-jerk interpolation (no torque spikes, no "kicks"),
 *   3. returns false immediately if "stop" was requested.
 */
#include <math.h>
#include "esp_timer.h"
#include "esp_log.h"
#include "motion_internal.h"

#define N(k) ((int)(sizeof(k) / sizeof((k)[0])))
#define TWO_PI 6.28318530718f

static const char *TAG = "anim";

/* Seconds since t0 */
static inline float since(int64_t t0)
{
    return (float)(esp_timer_get_time() - t0) / 1e6f;
}

/* Smooth 0->1->0 envelope: rise during `in` s, fall during the last `out` s of `total` s */
static float envelope(float t, float total, float in, float out)
{
    float e = 1.0f;
    if (t < in) {
        e = ease_apply(EASE_MINJERK, t / in);
    }
    if (t > total - out) {
        float d = ease_apply(EASE_MINJERK, (total - t) / out);
        e = fminf(e, d);
    }
    return fmaxf(e, 0.0f);
}

/* ------------------------------------------------------------------ */
static bool anim_good_boy(void)
{
    // Tail-wag with the rear legs in counter-phase: amplitude builds up then fades out
    const float total = 1.8f, freq = 3.5f, amp = 18.0f;
    const int64_t t0 = esp_timer_get_time();
    for (;;) {
        if (!mv_tick()) {
            return false;
        }
        float t = since(t0);
        if (t > total) {
            break;
        }
        float s = amp * envelope(t, total, 0.3f, 0.7f) * sinf(TWO_PI * freq * t);
        pose_t p = POSE(90, 90, 90 + s, 90 - s);
        mv_write(&p);
    }
    return mv_to(POSE_STAND, 250, EASE_MINJERK);
}

static bool anim_sit(void)
{
    static const keyframe_t k[] = {
        {POSE(75, 75, 90, 90), 600, 150},   // front legs back a bit: weight moves forward
        {POSE(85, 85, 115, 115), 700, 100}, // rear legs start folding under the body
        {POSE(90, 90, 135, 135), 500, 300}, // final sit
    };
    return mv_keyframes(k, N(k));
}

static const keyframe_t k_lie[] = {
    {POSE(60, 60, 90, 90), 600, 150},  // front legs sweep back first
    {POSE(80, 80, 60, 60), 600, 100},  // rear follows, body lowers
    {POSE(175, 175, 5, 5), 1000, 300}, // flat (soft limits keep it off the end stops)
};

static bool anim_lie(void)
{
    return mv_keyframes(k_lie, N(k_lie));
}

static bool anim_stretch(void)
{
    static const keyframe_t k[] = {
        {POSE(160, 160, 90, 90), 1000, 600}, // front legs reach forward
        {POSE_STAND, 800, 300},
        {POSE(90, 90, 30, 30), 1000, 600},   // rear legs push back
        {POSE_STAND, 800, 200},
    };
    return mv_keyframes(k, N(k));
}

static bool anim_dance(void)
{
    // 1. Swagger: diagonal dips
    static const keyframe_t swagger[] = {
        {POSE(60, 90, 90, 60), 350, 100},
        {POSE(90, 60, 60, 90), 350, 100},
    };
    for (int i = 0; i < 4; i++) {
        if (!mv_keyframes(swagger, N(swagger))) {
            return false;
        }
    }
    // 2. Lean forward / back, getting faster
    static const keyframe_t lean[] = {
        {POSE_STAND, 400, 200},
        {POSE(120, 120, 120, 120), 600, 300}, {POSE(60, 60, 60, 60), 600, 300},
        {POSE(120, 120, 120, 120), 500, 200}, {POSE(60, 60, 60, 60), 500, 200},
        {POSE(120, 120, 120, 120), 400, 150}, {POSE(60, 60, 60, 60), 400, 150},
        {POSE_STAND, 500, 300},
    };
    if (!mv_keyframes(lean, N(lean))) {
        return false;
    }
    // 3. Lie down with a dramatic hold
    static const keyframe_t down[] = {
        {POSE(60, 60, 90, 90), 500, 150},
        {POSE(80, 80, 60, 60), 500, 100},
        {POSE(175, 175, 5, 5), 800, 800},
    };
    if (!mv_keyframes(down, N(down))) {
        return false;
    }
    // 4. Floor shimmy
    static const keyframe_t shimmy[] = {
        {POSE(167, 175, 5, 13), 250, 50},
        {POSE(175, 167, 13, 5), 250, 50},
    };
    for (int i = 0; i < 5; i++) {
        if (!mv_keyframes(shimmy, N(shimmy))) {
            return false;
        }
    }
    if (!mv_to(POSE(175, 175, 5, 5), 300, EASE_MINJERK) || !mv_hold(400)) {
        return false;
    }
    // 5. Get back up (posture-aware sequence)
    return mv_stand_safely();
}

/* Weight shift that unloads the front-left leg: rear legs forward, front-right slightly back */
#define POSE_PAW_READY POSE(90, 84, 105, 105)

static bool anim_hello(void)
{
    static const keyframe_t up[] = {
        {POSE_PAW_READY, 600, 200},
        {POSE(150, 84, 105, 105), 500, 100},
    };
    if (!mv_keyframes(up, N(up))) {
        return false;
    }
    static const keyframe_t wave[] = {
        {POSE(125, 84, 105, 105), 220, 0},
        {POSE(150, 84, 105, 105), 220, 0},
    };
    for (int i = 0; i < 3; i++) {
        if (!mv_keyframes(wave, N(wave))) {
            return false;
        }
    }
    return mv_to(POSE_PAW_READY, 500, EASE_MINJERK) && mv_hold(150) && mv_careful(POSE_STAND);
}

static bool anim_shake(void)
{
    static const keyframe_t k[] = {
        {POSE_PAW_READY, 600, 200},
        {POSE(140, 84, 105, 105), 600, 300},
        {POSE(128, 84, 105, 105), 400, 0},
        {POSE(140, 84, 105, 105), 400, 0},
        {POSE(128, 84, 105, 105), 400, 0},
        {POSE(140, 84, 105, 105), 400, 600},
        {POSE_PAW_READY, 600, 150},
    };
    return mv_keyframes(k, N(k)) && mv_careful(POSE_STAND);
}

static bool anim_bow(void)
{
    static const keyframe_t k[] = {
        {POSE(150, 150, 80, 80), 900, 400}, // chest down, rear up
        {POSE(150, 150, 70, 90), 200, 0},   // little rear wag
        {POSE(150, 150, 90, 70), 200, 0},
        {POSE(150, 150, 70, 90), 200, 0},
        {POSE(150, 150, 80, 80), 200, 600},
    };
    return mv_keyframes(k, N(k)) && mv_careful(POSE_STAND);
}

static bool anim_wiggle(void)
{
    // Left legs and right legs in counter-phase: the body twists left/right
    const float total = 3.2f, freq = 1.25f, amp = 15.0f;
    const int64_t t0 = esp_timer_get_time();
    for (;;) {
        if (!mv_tick()) {
            return false;
        }
        float t = since(t0);
        if (t > total) {
            break;
        }
        float s = amp * envelope(t, total, 0.5f, 0.5f) * sinf(TWO_PI * freq * t);
        pose_t p = POSE(90 + s, 90 - s, 90 + s, 90 - s);
        mv_write(&p);
    }
    return mv_to(POSE_STAND, 300, EASE_MINJERK);
}

static bool anim_sleep(void)
{
    // Same as lie down, slower; the motion task releases the servos afterwards
    static const keyframe_t k[] = {
        {POSE(60, 60, 90, 90), 800, 200},
        {POSE(80, 80, 60, 60), 800, 150},
        {POSE(175, 175, 5, 5), 1300, 500},
    };
    return mv_keyframes(k, N(k));
}

static bool anim_nod(void)
{
    // "I heard you": tiny, quick and quiet, only from a standing pose
    if (mv_posture() != POSTURE_STAND) {
        return true;
    }
    return mv_to(POSE(84, 84, 90, 90), 120, EASE_MINJERK) && mv_to(POSE_STAND, 150, EASE_MINJERK);
}

/* ------------------------------------------------------------------ */
bool anim_run(cmd_t cmd)
{
    if (cmd == CMD_NOD) {
        return anim_nod();
    }
    // Always start from a safe stand, whatever the previous command left us in
    if (!mv_stand_safely()) {
        return false;
    }
    switch (cmd) {
    case CMD_GOOD_BOY: return anim_good_boy();
    case CMD_SIT:      return anim_sit();
    case CMD_LIE:      return anim_lie();
    case CMD_STRETCH:  return anim_stretch();
    case CMD_DANCE:    return anim_dance();
    case CMD_HELLO:    return anim_hello();
    case CMD_SHAKE:    return anim_shake();
    case CMD_BOW:      return anim_bow();
    case CMD_WIGGLE:   return anim_wiggle();
    case CMD_SLEEP:    return anim_sleep();
    default:
        ESP_LOGW(TAG, "no animation for command %d", cmd);
        return true;
    }
}

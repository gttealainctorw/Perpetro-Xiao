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
#include "settings.h"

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
    // Tail-wag with the rear legs in counter-phase: amplitude builds up then fades out.
    // The robot is heavy at the back: a rear foot swinging forward of vertical can tip it over
    // backwards, so the wag is centred with the rear feet slightly back (wider stance) and
    // stays small: each rear foot moves between 89 and 111, i.e. never forward of vertical.
    const float total = 1.8f, freq = 3.0f, amp = 11.0f;
    if (!mv_to(POSE(95, 95, 100, 100), 350, EASE_MINJERK)) {
        return false;
    }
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
        pose_t p = POSE(95, 95, 100 + s, 100 - s);
        mv_write(&p);
    }
    return mv_to(POSE_STAND, 350, EASE_MINJERK);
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
    {POSE(80, 80, 120, 120), 600, 100}, // rear feet back, body lowers
    {POSE(175, 175, 175, 175), 1000, 300}, // flat: front feet forward, rear feet back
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
        {POSE(90, 90, 150, 150), 1000, 600}, // rear legs push back
        {POSE_STAND, 800, 200},
    };
    return mv_keyframes(k, N(k));
}

static bool anim_dance(void)
{
    // 1. Swagger: diagonal dips
    static const keyframe_t swagger[] = {
        {POSE(60, 90, 90, 105), 350, 100},
        {POSE(90, 60, 105, 90), 350, 100},
    };
    for (int i = 0; i < 4; i++) {
        if (!mv_keyframes(swagger, N(swagger))) {
            return false;
        }
    }
    // 2. Lean forward / back, getting faster
    static const keyframe_t lean[] = {
        {POSE_STAND, 400, 200},
        {POSE(120, 120, 120, 120), 600, 300}, {POSE(65, 65, 100, 100), 600, 300},
        {POSE(120, 120, 120, 120), 500, 200}, {POSE(65, 65, 100, 100), 500, 200},
        {POSE(120, 120, 120, 120), 400, 150}, {POSE(65, 65, 100, 100), 400, 150},
        {POSE_STAND, 500, 300},
    };
    if (!mv_keyframes(lean, N(lean))) {
        return false;
    }
    // 3. Lie down with a dramatic hold
    static const keyframe_t down[] = {
        {POSE(60, 60, 90, 90), 500, 150},
        {POSE(80, 80, 120, 120), 500, 100},
        {POSE(175, 175, 175, 175), 800, 800},
    };
    if (!mv_keyframes(down, N(down))) {
        return false;
    }
    // 4. Floor shimmy
    static const keyframe_t shimmy[] = {
        {POSE(167, 175, 175, 167), 250, 50},
        {POSE(175, 167, 167, 175), 250, 50},
    };
    for (int i = 0; i < 5; i++) {
        if (!mv_keyframes(shimmy, N(shimmy))) {
            return false;
        }
    }
    if (!mv_to(POSE(175, 175, 175, 175), 300, EASE_MINJERK) || !mv_hold(400)) {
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
        {POSE(150, 150, 100, 100), 900, 400}, // chest down, rear up
        {POSE(150, 150, 110, 95), 200, 0},  // little rear wag
        {POSE(150, 150, 95, 110), 200, 0},
        {POSE(150, 150, 110, 95), 200, 0},
        {POSE(150, 150, 100, 100), 200, 600},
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
        {POSE(80, 80, 120, 120), 800, 150},
        {POSE(175, 175, 175, 175), 1300, 500},
    };
    return mv_keyframes(k, N(k));
}

/* "I heard you" after "Jarvis": raise the LEFT front paw (or a small nod, see `wake_ack`) */
static bool anim_ack(void)
{
    const posture_t ps = mv_posture();
    if (g_cfg.wake_ack == 2) {
        if (ps != POSTURE_STAND) {
            return true;
        }
        return mv_to(POSE(84, 84, 90, 90), 120, EASE_MINJERK) && mv_to(POSE_STAND, 150, EASE_MINJERK);
    }
    if (ps == POSTURE_SIT) {
        // Sitting: the rear carries the weight, the paw can go up directly
        const pose_t c = mv_pose();
        pose_t up = c;
        up.a[LEG_FL] = 135;
        return mv_to(up, 300, EASE_MINJERK) && mv_hold(250) && mv_to(c, 300, EASE_MINJERK);
    }
    // Standing: quick weight shift to the other three legs, paw up, back down
    static const keyframe_t k[] = {
        {POSE_PAW_READY, 350, 0},
        {POSE(140, 84, 105, 105), 300, 250},
        {POSE_PAW_READY, 300, 0},
        {POSE_STAND, 350, 0},
    };
    return mv_keyframes(k, N(k));
}

/* ------------------------------------------------------------------ */
/* Fun movements                                                       */
/* ------------------------------------------------------------------ */

/* Run an oscillation for `total` s: fn() builds the pose from s = envelope * sin(2 pi f t) */
typedef void (*osc_fn_t)(float s, float env, float t, pose_t *p);

static bool osc_run(float total, float freq, float ramp, osc_fn_t fn)
{
    const int64_t t0 = esp_timer_get_time();
    for (;;) {
        if (!mv_tick()) {
            return false;
        }
        const float t = since(t0);
        if (t > total) {
            return true;
        }
        const float env = envelope(t, total, ramp, ramp);
        const float s = env * sinf(TWO_PI * freq * t);
        pose_t p;
        fn(s, env, t, &p);
        // heavy at the back: keep the rear feet a bit back while dancing (never far forward)
        p.a[LEG_BL] += 12.0f * env;
        p.a[LEG_BR] += 12.0f * env;
        mv_write(&p);
    }
}

static void f_bounce(float s, float env, float t, pose_t *p)   { *p = POSE(90 + 10 * s, 90 + 10 * s, 90 + 10 * s, 90 + 10 * s); }
static void f_twist(float s, float env, float t, pose_t *p)    { *p = POSE(90 + 18 * s, 90 - 18 * s, 90 + 18 * s, 90 - 18 * s); }
static void f_headbang(float s, float env, float t, pose_t *p) { *p = POSE(90 + 14 * s, 90 + 14 * s, 90, 90); }
static void f_rearbang(float s, float env, float t, pose_t *p) { *p = POSE(90, 90, 90 + 14 * s, 90 + 14 * s); }
static void f_seesaw(float s, float env, float t, pose_t *p)   { *p = POSE(90 + 14 * s, 90 + 14 * s, 90 - 14 * s, 90 - 14 * s); }
static void f_tailwag(float s, float env, float t, pose_t *p)  { *p = POSE(90, 90, 90 + 15 * s, 90 - 15 * s); }
static void f_march(float s, float env, float t, pose_t *p)    { *p = POSE(90 + 12 * s, 90 - 12 * s, 90 - 12 * s, 90 + 12 * s); }

static void f_happy(float s, float env, float t, pose_t *p)
{
    // quick small bounce (4 Hz) + tail wag (2 Hz)
    const float b = 6.0f * s;
    const float w = 15.0f * env * sinf(TWO_PI * 2.0f * t);
    *p = POSE(90 + b, 90 + b, 90 + b + w, 90 + b - w);
}

static bool paw_wave(bool left)
{
    const pose_t ready = left ? POSE_PAW_READY : POSE(84, 90, 105, 105);
    pose_t up = ready, mid = ready;
    const int leg = left ? LEG_FL : LEG_FR;
    up.a[leg] = 150;
    mid.a[leg] = 125;
    if (!mv_to(ready, 450, EASE_MINJERK) || !mv_to(up, 400, EASE_MINJERK)) {
        return false;
    }
    for (int i = 0; i < 2; i++) {
        if (!mv_to(mid, 200, EASE_MINJERK) || !mv_to(up, 200, EASE_MINJERK)) {
            return false;
        }
    }
    return mv_to(ready, 350, EASE_MINJERK) && mv_to(POSE_STAND, 400, EASE_MINJERK);
}

/* Second choreography: bounce, twist, waves with both paws, head-bang, tail wag, "ta-da" */
static bool anim_party(void)
{
    if (!osc_run(2.5f, 2.0f, 0.4f, f_bounce) || !osc_run(2.4f, 1.67f, 0.4f, f_twist)) {
        return false;
    }
    if (!paw_wave(true) || !mv_hold(150) || !paw_wave(false) || !mv_hold(150)) {
        return false;
    }
    if (!osc_run(2.0f, 3.0f, 0.3f, f_headbang) || !osc_run(1.5f, 4.0f, 0.3f, f_tailwag)) {
        return false;
    }
    static const keyframe_t tada[] = {
        {POSE(120, 120, 105, 105), 500, 900}, // "ta-da!"
        {POSE_STAND, 700, 0},
    };
    return mv_keyframes(tada, N(tada));
}

static bool anim_pushups(void)
{
    static const keyframe_t down_up[] = {
        {POSE(140, 140, 95, 95), 600, 150}, // chest down
        {POSE(100, 100, 95, 95), 600, 150}, // push up
    };
    if (!mv_to(POSE(100, 100, 95, 95), 500, EASE_MINJERK)) {
        return false;
    }
    for (int i = 0; i < 5; i++) {
        if (!mv_keyframes(down_up, N(down_up))) {
            return false;
        }
    }
    return mv_careful(POSE_STAND);
}

static bool anim_happy(void)
{
    return osc_run(2.5f, 4.0f, 0.3f, f_happy) && mv_to(POSE_STAND, 250, EASE_MINJERK);
}

static bool anim_play_dead(void)
{
    static const keyframe_t k[] = {
        {POSE(70, 70, 90, 90), 400, 100},
        {POSE(80, 80, 120, 120), 450, 50},
        {POSE(175, 175, 175, 175), 800, 900}, // "bang!"
        {POSE(175, 175, 158, 175), 150, 150}, // twitch
        {POSE(175, 175, 175, 175), 150, 300},
        {POSE(175, 175, 162, 175), 150, 150},
        {POSE(175, 175, 175, 175), 150, 1500},
    };
    return mv_keyframes(k, N(k)); // stays down: the next command gets up safely
}

static bool anim_scratch(void)
{
    // weight off the back-right leg, then a quick scratch like a dog behind its ear
    static const keyframe_t shift[] = {
        {POSE(84, 90, 100, 100), 500, 200},
        {POSE(84, 90, 100, 118), 300, 0},
    };
    if (!mv_keyframes(shift, N(shift))) {
        return false;
    }
    const int64_t t0 = esp_timer_get_time();
    for (;;) {
        if (!mv_tick()) {
            return false;
        }
        const float t = since(t0);
        if (t > 1.8f) {
            break;
        }
        pose_t p = POSE(84, 90, 100, 118 + 12.0f * envelope(t, 1.8f, 0.3f, 0.3f) * sinf(TWO_PI * 5.0f * t));
        mv_write(&p);
    }
    return mv_to(POSE(84, 90, 100, 100), 300, EASE_MINJERK) && mv_careful(POSE_STAND);
}

static bool anim_march(void)
{
    return osc_run(4.0f, 1.5f, 0.6f, f_march) && mv_to(POSE_STAND, 250, EASE_MINJERK);
}

static bool anim_rock(void)
{
    if (!osc_run(1.6f, 3.0f, 0.2f, f_headbang) || !osc_run(1.6f, 3.0f, 0.2f, f_rearbang) ||
        !osc_run(2.4f, 1.5f, 0.4f, f_seesaw)) {
        return false;
    }
    static const keyframe_t tada[] = {
        {POSE(120, 120, 105, 105), 450, 800},
        {POSE_STAND, 600, 0},
    };
    return mv_keyframes(tada, N(tada));
}

static bool anim_spin(void)
{
    return gait_run_n(CMD_LEFT, g_cfg.turn_cycles * 2) && osc_run(1.5f, 4.0f, 0.3f, f_tailwag) &&
           mv_to(POSE_STAND, 250, EASE_MINJERK);
}

/* ------------------------------------------------------------------ */
bool anim_run(cmd_t cmd)
{
    if (cmd == CMD_ACK) {
        return anim_ack();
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
    case CMD_PARTY:    return anim_party();
    case CMD_PUSHUPS:  return anim_pushups();
    case CMD_HAPPY:    return anim_happy();
    case CMD_PLAY_DEAD:return anim_play_dead();
    case CMD_SCRATCH:  return anim_scratch();
    case CMD_MARCH:    return anim_march();
    case CMD_ROCK:     return anim_rock();
    case CMD_SPIN:     return anim_spin();
    default:
        ESP_LOGW(TAG, "no animation for command %d", cmd);
        return true;
    }
}

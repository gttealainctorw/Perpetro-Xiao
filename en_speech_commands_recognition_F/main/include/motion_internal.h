#pragma once
/*
 * PerPetro-XIAO — building blocks for animations and gaits.
 * Only call these from code running inside the motion task (animations.c, gait.c).
 *
 * Every blocking primitive returns false as soon as "stop" was requested:
 * animations must then return immediately (`if (!mv_...) return false;`).
 */
#include <stdbool.h>
#include <stdint.h>
#include "servo_hal.h"
#include "commands.h"

#define MOTION_PERIOD_MS 20 // servo frame: MG90S reads one pulse every 20 ms

typedef enum {
    EASE_LINEAR = 0,
    EASE_SMOOTH,  // smoothstep 3t^2-2t^3 (C1)
    EASE_MINJERK, // 10t^3-15t^4+6t^5: zero velocity AND acceleration at both ends (default)
} ease_t;

typedef enum {
    POSTURE_STAND = 0,
    POSTURE_SIT,
    POSTURE_LIE,
    POSTURE_OTHER,
} posture_t;

/* One keyframe: go to `pose` in `ms`, then hold `hold_ms`. */
typedef struct {
    pose_t pose;
    uint16_t ms;
    uint16_t hold_ms;
} keyframe_t;

float ease_apply(ease_t e, float t);

bool mv_tick(void);                                // wait for the next 20 ms frame
void mv_write(const pose_t *p);                    // output a pose right now
pose_t mv_pose(void);                              // last pose sent
bool mv_to(pose_t target, uint32_t ms, ease_t e);  // timed interpolation
bool mv_hold(uint32_t ms);                         // keep the current pose
bool mv_keyframes(const keyframe_t *k, int n);     // play a keyframe table (min-jerk)
bool mv_careful(pose_t target);                    // speed-limited, one leg pair at a time
bool mv_stand_safely(void);                        // posture-aware return to stand
posture_t mv_posture(void);
const char *posture_name(posture_t p);

/* Implemented in animations.c / gait.c */
bool anim_run(cmd_t cmd);
bool gait_run(cmd_t cmd);
bool gait_run_n(cmd_t cmd, int cycles); // same, with an explicit number of cycles

#pragma once
/*
 * PerPetro-XIAO — servo hardware layer (LEDC, 50 Hz, 14-bit).
 *
 * Works in *logical* degrees, the same convention as the original animations:
 *   90 deg  = leg straight down
 *   > 90    = foot swung AWAY from the body centre: front feet forward, rear feet backward
 *   < 90    = foot tucked under the belly
 *   (checked on video of the real robot: the paw lifts forward, the sit puts the rear feet back)
 * FR and BL servos are mounted mirrored; the per-leg direction below compensates for it.
 *
 * Output is computed in microseconds with float precision (LEDC step ~1.22 us ~ 0.1 deg),
 * clamped to the per-leg soft limits in g_cfg.
 */
#include <stdbool.h>
#include "settings.h"

// GPIO pins (XIAO pads D2..D5)
#define SERVO_FL_GPIO 3
#define SERVO_FR_GPIO 4
#define SERVO_BL_GPIO 5
#define SERVO_BR_GPIO 6

#define SERVO_FREQ_HZ 50
#define SERVO_PERIOD_US 20000

typedef struct {
    float a[LEG_COUNT]; // logical degrees, indexed by leg_t
} pose_t;

#define POSE(fl, fr, bl, br) ((pose_t){{(fl), (fr), (bl), (br)}})
#define POSE_STAND POSE(90, 90, 90, 90)

void servo_hal_init(void);
/* Write a pose (clamped). Re-attaches the servos if they were released. */
void servo_hal_write(const pose_t *p);
/* Release torque on every servo (no PWM pulses). */
void servo_hal_detach(void);
bool servo_hal_attached(void);
float servo_hal_clamp(int leg, float deg);
/* Pulse width (us) that would be sent for this leg/angle — for diagnostics. */
float servo_hal_pulse_us(int leg, float deg);

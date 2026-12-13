#pragma once
/*
 * PerPetro-XIAO — motion engine (public API).
 *
 * One task owns the servos and runs at an exact 50 Hz period. It executes one command
 * at a time; while a command runs, new requests are rejected (only "stop" is honoured),
 * so commands are never queued up and executed late.
 *
 * Every command starts from a *safe* stand: the engine looks at the current posture
 * (standing, sitting, lying...) and returns to stand slowly, one leg pair at a time,
 * before starting the next movement. After each command it pauses (settle_ms) before
 * accepting another one.
 */
#include <stdbool.h>
#include "commands.h"
#include "servo_hal.h"

typedef enum {
    MOTION_OK = 0,
    MOTION_BUSY,
    MOTION_INVALID,
} motion_result_t;

void motion_init(void);

/* Start a command. Returns MOTION_BUSY if another command is running. */
motion_result_t motion_request(cmd_t cmd);
/* Move carefully to an arbitrary pose (console / calibration). */
motion_result_t motion_request_pose(pose_t pose);
/* Abort the running command and return carefully to stand (or just stand if idle). */
void motion_stop(void);

/* True while a command (not the wake-word acknowledgement) runs, including its settle pause. */
bool motion_busy(void);

void motion_print_status(void);

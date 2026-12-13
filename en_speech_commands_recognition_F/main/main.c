/*
 * PerPetro-XIAO — voice-controlled quadruped (Seeed Studio XIAO ESP32S3 Sense + 4x MG90S).
 *
 *   settings.c      NVS-backed calibration / tuning
 *   servo_hal.c     LEDC output in microseconds, per-leg calibration and soft limits
 *   motion.c        50 Hz motion engine, safe posture-aware transitions, stop
 *   animations.c    keyframe animations          gait.c   continuous gaits (CPG)
 *   voice.c         AFE + WakeNet ("Jarvis") + MultiNet7 (commands.c)
 *   console_cmds.c  serial console (type `help`)
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "settings.h"
#include "status_led.h"
#include "servo_hal.h"
#include "motion.h"
#include "voice.h"
#include "console_cmds.h"

void app_main(void)
{
    settings_init();
    status_led_init();
    servo_hal_init();
    motion_init(); // legs go to a gentle stand

    printf("\n=== PerPetro-XIAO ===\n"
           "Say \"Jarvis\", wait for the raised paw / LED, then a command.\n"
           "Serial console: type `help` (play <movement>, stop, status, cfg, set, save).\n\n");

    voice_start();
    console_start();
}

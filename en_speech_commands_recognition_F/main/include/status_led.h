#pragma once
/*
 * PerPetro-XIAO — status LED (XIAO ESP32S3 user LED, GPIO21, active low).
 *   on       = listening for a command
 *   blink    = command accepted
 *   off      = waiting for the wake word "Jarvis"
 */
#include <stdbool.h>

void status_led_init(void);
void status_led_set(bool on);
void status_led_blink(int times); // non-blocking, then returns to the last state set

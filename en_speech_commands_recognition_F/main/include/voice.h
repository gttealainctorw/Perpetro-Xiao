#pragma once
/*
 * PerPetro-XIAO — voice pipeline: PDM mic -> AFE -> WakeNet ("Jarvis") -> MultiNet7.
 *
 * Flow:
 *   waiting  : only the wake word is detected (LED off)
 *   listening: commands are recognised (LED on, raises the left paw as "I heard you").
 *              The window stays open while the robot moves and for listen_ms after each
 *              action, so several commands can be chained without repeating "Jarvis".
 *   While the robot moves, only "stop" is accepted: other commands are ignored (not queued),
 *   so nothing is executed late or by surprise.
 */
void voice_start(void);
void voice_print_status(void);
/* Print the raw microphone level once per second for `seconds` seconds. */
void voice_print_levels(int seconds);

#pragma once
/*
 * PerPetro-XIAO — robot commands and the voice phrases that trigger them.
 *
 * Several phrases map to the same command: MultiNet7 matches any of them, which is
 * the single biggest win for "understands me the first time".
 * To add a phrase, add a line to g_cmd_phrases[] in commands.c (lower-case English).
 */
#include <stddef.h>

typedef enum {
    CMD_NONE = -1,
    CMD_GOOD_BOY = 0,
    CMD_SIT,
    CMD_LIE,
    CMD_STRETCH,
    CMD_WALK,
    CMD_DANCE,
    CMD_STOP,
    CMD_STAND,
    CMD_BACK,
    CMD_LEFT,
    CMD_RIGHT,
    CMD_HELLO,
    CMD_SHAKE,
    CMD_BOW,
    CMD_WIGGLE,
    CMD_SLEEP,
    CMD_PARTY,
    CMD_PUSHUPS,
    CMD_HAPPY,
    CMD_PLAY_DEAD,
    CMD_SCRATCH,
    CMD_MARCH,
    CMD_ROCK,
    CMD_SPIN,
    CMD_COUNT,
    /* internal (not reachable by voice): "I heard you" gesture after the wake word */
    CMD_ACK = 100,
} cmd_t;

typedef struct {
    cmd_t id;
    const char *phrase;
} cmd_phrase_t;

extern const cmd_phrase_t g_cmd_phrases[];
extern const size_t g_cmd_phrase_count;

const char *cmd_name(cmd_t cmd);          // short name used by the console ("sit", "walk", ...)
cmd_t cmd_from_name(const char *name);    // CMD_NONE if unknown

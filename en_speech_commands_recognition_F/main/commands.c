#include "commands.h"

#include <string.h>

/*
 * Voice phrases (MultiNet7 English, plain lower-case text).
 * Tips: 2-4 syllables recognise best; avoid two commands that differ by one short word.
 */
const cmd_phrase_t g_cmd_phrases[] = {
    {CMD_GOOD_BOY, "good boy"},
    {CMD_GOOD_BOY, "good dog"},
    {CMD_GOOD_BOY, "good job"},

    {CMD_SIT, "sit down"},
    {CMD_SIT, "sit"},
    {CMD_SIT, "take a seat"},

    {CMD_LIE, "lie down"},
    {CMD_LIE, "lay down"},

    {CMD_STRETCH, "stretch"},
    {CMD_STRETCH, "stretch out"},

    {CMD_WALK, "walk"},
    {CMD_WALK, "walk forward"},
    {CMD_WALK, "go forward"},
    {CMD_WALK, "come here"},

    {CMD_DANCE, "dance"},
    {CMD_DANCE, "lets dance"},
    {CMD_DANCE, "dance for me"},

    {CMD_STOP, "stop"},
    {CMD_STOP, "stop it"},
    {CMD_STOP, "freeze"},

    {CMD_STAND, "stand up"},
    {CMD_STAND, "get up"},

    // (no "walk back": it starts with "walk", which could fire the forward walk early)
    {CMD_BACK, "go back"},
    {CMD_BACK, "back up"},
    {CMD_BACK, "move back"},

    {CMD_LEFT, "turn left"},
    {CMD_LEFT, "go left"},

    {CMD_RIGHT, "turn right"},
    {CMD_RIGHT, "go right"},

    {CMD_HELLO, "say hello"},
    {CMD_HELLO, "hello"},
    {CMD_HELLO, "say hi"},

    {CMD_SHAKE, "shake hands"},
    {CMD_SHAKE, "give me your paw"},
    {CMD_SHAKE, "give me five"},

    {CMD_BOW, "bow"},
    {CMD_BOW, "take a bow"},

    {CMD_WIGGLE, "wiggle"},
    {CMD_WIGGLE, "do a wiggle"},

    {CMD_SLEEP, "go to sleep"},
    {CMD_SLEEP, "good night"},

    {CMD_PARTY, "party time"},
    {CMD_PARTY, "lets party"},

    {CMD_PUSHUPS, "push ups"},
    {CMD_PUSHUPS, "do push ups"},
    {CMD_PUSHUPS, "work out"},

    {CMD_HAPPY, "be happy"},
    {CMD_HAPPY, "are you happy"},

    {CMD_PLAY_DEAD, "play dead"},
    {CMD_PLAY_DEAD, "bang bang"},

    // (no plain "scratch": too close to "stretch")
    {CMD_SCRATCH, "scratch your ear"},
    {CMD_SCRATCH, "are you itchy"},

    {CMD_MARCH, "march"},
    {CMD_MARCH, "march in place"},

    {CMD_ROCK, "rock and roll"},
    {CMD_ROCK, "head bang"},

    {CMD_SPIN, "spin around"},
    {CMD_SPIN, "turn around"},
};
const size_t g_cmd_phrase_count = sizeof(g_cmd_phrases) / sizeof(g_cmd_phrases[0]);

static const struct {
    cmd_t id;
    const char *name;
} s_names[] = {
    {CMD_GOOD_BOY, "goodboy"}, {CMD_SIT, "sit"},     {CMD_LIE, "lie"},       {CMD_STRETCH, "stretch"},
    {CMD_WALK, "walk"},        {CMD_DANCE, "dance"}, {CMD_STOP, "stop"},     {CMD_STAND, "stand"},
    {CMD_BACK, "back"},        {CMD_LEFT, "left"},   {CMD_RIGHT, "right"},   {CMD_HELLO, "hello"},
    {CMD_SHAKE, "shake"},      {CMD_BOW, "bow"},     {CMD_WIGGLE, "wiggle"}, {CMD_SLEEP, "sleep"},
    {CMD_PARTY, "party"},      {CMD_PUSHUPS, "pushups"}, {CMD_HAPPY, "happy"}, {CMD_PLAY_DEAD, "playdead"},
    {CMD_SCRATCH, "scratch"},  {CMD_MARCH, "march"}, {CMD_ROCK, "rock"},     {CMD_SPIN, "spin"},
    {CMD_ACK, "ack"},
};

const char *cmd_name(cmd_t cmd)
{
    for (size_t i = 0; i < sizeof(s_names) / sizeof(s_names[0]); i++) {
        if (s_names[i].id == cmd) {
            return s_names[i].name;
        }
    }
    return "?";
}

cmd_t cmd_from_name(const char *name)
{
    for (size_t i = 0; i < sizeof(s_names) / sizeof(s_names[0]); i++) {
        if (strcmp(s_names[i].name, name) == 0) {
            return s_names[i].id;
        }
    }
    return CMD_NONE;
}

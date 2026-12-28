/* Buzzer patterns. No HAL and no waiting: call beeper_update() every tick and
 * set the buzzer pin to what it returns. */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "flight.h"

#define BEEPER_MAX_HEIGHT_M 999
/* 3 digits of up to 9 beeps and a gap each, then the pause and the repeat */
#define BEEPER_HEIGHT_NOTES (3 * 10 + 2)

typedef enum {
    NOTE_END,           /* stop: must be 0, so that an empty pattern is silent */
    NOTE_REPEAT,        /* go back to the start */
    NOTE_SHORT,
    NOTE_LONG,
    NOTE_FAST,
    NOTE_DIGIT_GAP,     /* silence between two digits */
    NOTE_PAUSE          /* silence before repeating */
} note_t;

/* Start from all zeros: silent. */
typedef struct {
    const note_t *pattern;      /* what is playing, NULL = nothing */
    uint8_t  position;
    uint32_t note_ms;           /* when the current note started */
    note_t   height[BEEPER_HEIGHT_NOTES];
} beeper_t;

/* Armed: 1 long. Disarmed: 2 short. Error: 5 fast. Replaces what is playing;
 * BEEP_NONE changes nothing. */
void beeper_play(beeper_t *b, beep_t beep, uint32_t now_ms);

/* Whole metres, digit by digit, repeating: 35 m = 3 beeps, gap, 5 beeps.
 * A zero is one long beep. */
void beeper_play_height(beeper_t *b, float height_m, uint32_t now_ms);

/* True = buzzer on */
bool beeper_update(beeper_t *b, uint32_t now_ms);

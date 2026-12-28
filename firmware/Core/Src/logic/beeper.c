#include "beeper.h"

#include <math.h>
#include <stddef.h>

typedef struct { uint16_t on_ms, off_ms; } note_time_t;

static const note_time_t note_times[] = {
    [NOTE_SHORT]     = {200, 250},
    [NOTE_LONG]      = {800, 250},
    [NOTE_FAST]      = {80, 80},
    [NOTE_DIGIT_GAP] = {0, 1000},
    [NOTE_PAUSE]     = {0, 2000},
};

static const note_t armed[]    = {NOTE_LONG, NOTE_END};
static const note_t disarmed[] = {NOTE_SHORT, NOTE_SHORT, NOTE_END};
static const note_t error[]    = {NOTE_FAST, NOTE_FAST, NOTE_FAST, NOTE_FAST, NOTE_FAST, NOTE_END};

static void start(beeper_t *b, const note_t *pattern, uint32_t now_ms)
{
    b->pattern = pattern;
    b->position = 0;
    b->note_ms = now_ms;
}

void beeper_play(beeper_t *b, beep_t beep, uint32_t now_ms)
{
    if (beep == BEEP_ARMED) {
        start(b, armed, now_ms);
    } else if (beep == BEEP_DISARMED) {
        start(b, disarmed, now_ms);
    } else if (beep == BEEP_ERROR) {
        start(b, error, now_ms);
    }
}

/* Add one digit to the pattern and return the new length */
static int add_digit(note_t *pattern, int length, int digit)
{
    if (digit == 0) {
        pattern[length++] = NOTE_LONG;
    }
    for (int i = 0; i < digit; i++) {
        pattern[length++] = NOTE_SHORT;
    }
    pattern[length++] = NOTE_DIGIT_GAP;
    return length;
}

void beeper_play_height(beeper_t *b, float height_m, uint32_t now_ms)
{
    int metres = (int)lroundf(fmaxf(0.0f, fminf(height_m, BEEPER_MAX_HEIGHT_M)));
    int length = 0;

    if (metres >= 100) {
        length = add_digit(b->height, length, metres / 100);
    }
    if (metres >= 10) {
        length = add_digit(b->height, length, metres / 10 % 10);
    }
    length = add_digit(b->height, length, metres % 10);
    b->height[length++] = NOTE_PAUSE;
    b->height[length] = NOTE_REPEAT;

    start(b, b->height, now_ms);
}

bool beeper_update(beeper_t *b, uint32_t now_ms)
{
    if (b->pattern == NULL || b->pattern[b->position] == NOTE_END) {
        return false;
    }

    note_time_t time = note_times[b->pattern[b->position]];
    if (now_ms - b->note_ms >= (uint32_t)time.on_ms + time.off_ms) {
        b->note_ms = now_ms;
        b->position++;
        if (b->pattern[b->position] == NOTE_REPEAT) {
            b->position = 0;
        }
        if (b->pattern[b->position] == NOTE_END) {
            return false;
        }
        time = note_times[b->pattern[b->position]];
    }
    return now_ms - b->note_ms < time.on_ms;
}

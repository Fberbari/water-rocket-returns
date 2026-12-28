/* Plays each pattern on a 10 ms tick and writes down what is heard:
 * f = fast, s = short, L = long beep, space = digit gap, | = pause. */
#include <string.h>
#include "beeper.h"
#include "check.h"

static beeper_t b;
static char heard[200];

static void listen(uint32_t start, int ms)
{
    int on = 0, off = 0, n = 0;
    for (int t = 0; t < ms; t += 10) {
        if (beeper_update(&b, start + (uint32_t)t)) {
            if (off >= 3000) {
                heard[n++] = '|';
            } else if (off >= 1000) {
                heard[n++] = ' ';
            }
            off = 0;
            on += 10;
        } else {
            if (on > 0) {
                heard[n++] = on == 80 ? 'f' : on == 200 ? 's' : on == 800 ? 'L' : '?';
            }
            on = 0;
            off += 10;
        }
    }
    heard[n] = '\0';
}

static void check_height(float height_m, const char *expected)
{
    beeper_play_height(&b, height_m, 0);
    listen(0, 60000);
    if (strncmp(heard, expected, strlen(expected)) != 0) {
        printf("%.1f m: heard \"%s\"\n", (double)height_m, heard);
        CHECK(!"wrong height pattern");
    }
}

int main(void)
{
    /* Silent until told otherwise */
    listen(0, 5000);
    CHECK(strcmp(heard, "") == 0);
    beeper_play(&b, BEEP_NONE, 0); listen(0, 5000);
    CHECK(strcmp(heard, "") == 0);

    /* Played once, also across the 32-bit millisecond wrap */
    uint32_t starts[] = {0, 0xFFFFFFFFu - 300u};
    for (int i = 0; i < 2; i++) {
        beeper_play(&b, BEEP_ARMED, starts[i]);    listen(starts[i], 10000);
        CHECK(strcmp(heard, "L") == 0);
        beeper_play(&b, BEEP_DISARMED, starts[i]); listen(starts[i], 10000);
        CHECK(strcmp(heard, "ss") == 0);
        beeper_play(&b, BEEP_ERROR, starts[i]);    listen(starts[i], 10000);
        CHECK(strcmp(heard, "fffff") == 0);
    }

    /* Heights repeat, round to the nearest metre and stay within 0-999 */
    check_height(35.1f, "sss sssss|sss sssss|");
    check_height(34.6f, "sss sssss|");
    check_height(40.0f, "ssss L|ssss L|");
    check_height(105.0f, "s L sssss|");
    check_height(7.0f, "sssssss|");
    check_height(0.0f, "L|L|");
    check_height(-3.0f, "L|");
    check_height(5000.0f, "sssssssss sssssssss sssssssss|");

    /* A new pattern replaces a repeating one */
    beeper_play_height(&b, 35, 0); listen(0, 1000);
    beeper_play(&b, BEEP_ARMED, 1000); listen(1000, 20000);
    CHECK(strcmp(heard, "L") == 0);
    return 0;
}

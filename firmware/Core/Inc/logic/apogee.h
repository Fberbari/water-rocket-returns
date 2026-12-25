#pragma once

/* Apogee detection from unfiltered barometric height: apogee has passed once
 * the height has stayed CFG_APOGEE_DROP_M below its maximum for
 * CFG_APOGEE_HOLD_S.
 *
 * Known limit: one reading that is too high while climbing sets a false
 * maximum and can deploy early. Accepted for the first flights; see
 * docs/PROJECT_CONTEXT.md. */
#include <stdbool.h>

/* Start from all zeros. */
typedef struct {
    float max_h;        /* highest reading so far (m) */
    float falling_s;    /* how long the height has been below the maximum */
} apogee_t;

/* Feed one reading taken dt_s after the previous one. Readings are ignored
 * until `decide` is set, once the lockout is over. True = apogee passed. */
bool apogee_update(apogee_t *a, float height_m, float dt_s, bool decide);

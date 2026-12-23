#include "apogee.h"
#include "flight_config.h"

bool apogee_update(apogee_t *a, float height_m, float dt_s, bool decide)
{
    if (!decide) {
        return false;       /* ignore launch pressure kicks entirely */
    }

    if (height_m > a->max_h) {
        a->max_h = height_m;            /* still climbing */
        a->falling_s = 0.0f;
    } else if (height_m < a->max_h - CFG_APOGEE_DROP_M) {
        a->falling_s += dt_s;           /* clearly below the maximum */
    } else {
        a->falling_s = 0.0f;            /* near the maximum: not sure yet */
    }

    return a->falling_s >= CFG_APOGEE_HOLD_S;
}

#include "flight.h"
#include "altitude.h"
#include "flight_config.h"

#define GROUND_BLOCK_MS 1000u
#define BUTTON_RELEASE_MS 50u

void flight_init(flight_t *f)
{
    *f = (flight_t){0};
    f->button_held = true;      /* a button held at boot must be released first */
}

/* One press = one event. The lockout counts from when the button was last down
 * (released = up for BUTTON_RELEASE_MS), so contact bounce is ignored too.
 * It also covers the first CFG_BUTTON_LOCKOUT_MS after boot. */
static bool button_pressed(flight_t *f, const flight_in_t *in)
{
    uint32_t since = in->now_ms - f->button_ms;

    if (f->button_held) {
        if (in->button_down) {
            f->button_ms = in->now_ms;
        } else if (since >= BUTTON_RELEASE_MS) {
            f->button_held = false;
        }
        return false;
    }
    if (!in->button_down || since < CFG_BUTTON_LOCKOUT_MS) {
        return false;
    }

    f->button_held = true;
    f->button_ms = in->now_ms;
    return true;
}

/* Rolling ground pressure in 1 s averages. The one before the latest is used,
 * so it always ends at least 1 s before launch is detected. */
static void track_ground(flight_t *f, float p, float temp_c, uint32_t now)
{
    if (f->ground_count == 0) {
        f->ground_sum = 0.0f;
        f->ground_start_ms = now;
    }
    f->ground_sum += p;
    f->ground_count++;
    f->ground_temp_c = temp_c;

    float avg = f->ground_sum / (float)f->ground_count;
    if (!f->ground_ready) {
        f->ground_pa = f->ground_latest_pa = avg;
    }
    if (now - f->ground_start_ms >= GROUND_BLOCK_MS) {
        f->ground_pa = f->ground_latest_pa;
        f->ground_latest_pa = avg;
        f->ground_ready = true;
        f->ground_count = 0;
    }
}

/* A sensor never seen has time 0, which is stale by the time the button works. */
static bool sensors_fresh(const flight_t *f, uint32_t now)
{
    return now - f->imu_ms < CFG_SENSOR_STALE_MS &&
           now - f->baro_ms < CFG_SENSOR_STALE_MS;
}

/* True once acceleration has stayed high for the hold time. */
static bool launch_detected(flight_t *f, const flight_in_t *in)
{
    if (!in->imu_new) {
        return false;
    }
    int64_t sq = 0;
    for (int i = 0; i < 3; i++) {
        sq += (int64_t)in->accel_mg[i] * in->accel_mg[i];
    }

    if (sq <= (int64_t)CFG_LAUNCH_MG * CFG_LAUNCH_MG) {
        f->accel_high = false;
        return false;
    }
    if (!f->accel_high) {
        f->accel_high = true;
        f->accel_high_ms = in->now_ms;
    }
    return in->now_ms - f->accel_high_ms >= CFG_LAUNCH_HOLD_MS;
}

static void deploy(flight_t *f, bool by_timer)
{
    f->state = FLIGHT_DEPLOYED;
    f->timer_deploy = by_timer;
}

flight_out_t flight_step(flight_t *f, const flight_in_t *in)
{
    const uint32_t now = in->now_ms;
    flight_out_t out = {0};
    bool pressed = button_pressed(f, in);
    uint32_t baro_gap = now - f->baro_ms;

    if (in->imu_new) {
        f->imu_ms = now;
    }
    bool baro = in->baro_new && in->pressure_pa > CFG_PRESSURE_MIN_PA &&
                in->pressure_pa < CFG_PRESSURE_MAX_PA;
    if (baro) {
        f->baro_ms = now;
        if (f->state == FLIGHT_IDLE || f->state == FLIGHT_ARMED) {
            track_ground(f, in->pressure_pa, in->temp_c, now);
        }
        f->height_m = altitude_m(f->ground_pa, in->pressure_pa, f->ground_temp_c);
    }

    switch (f->state) {
    case FLIGHT_IDLE:
        if (!pressed) {
            break;
        }
        if (sensors_fresh(f, now) && in->battery_mv >= CFG_MIN_BATTERY_MV) {
            f->state = FLIGHT_ARMED;
            f->accel_high = false;
            out.beep = BEEP_ARMED;
            out.erase_log = true;
        } else {
            out.beep = BEEP_ERROR;
        }
        break;

    case FLIGHT_ARMED:
        if (pressed) {
            f->state = FLIGHT_IDLE;
            out.beep = BEEP_DISARMED;
            break;
        }
        if (launch_detected(f, in)) {
            f->state = FLIGHT_ASCENT;
            f->launch_ms = f->accel_high_ms;
            break;
        }
        /* Warn, but stay armed: with a dead barometer the timer still works. */
        if (sensors_fresh(f, now)) {
            f->stale_warned = false;
        } else if (!f->stale_warned) {
            f->stale_warned = true;
            out.beep = BEEP_ERROR;
        }
        break;

    case FLIGHT_ASCENT: {
        uint32_t t = now - f->launch_ms;
        if (baro && apogee_update(&f->apogee, f->height_m, (float)baro_gap * 0.001f,
                                  t >= CFG_APOGEE_LOCKOUT_MS)) {
            deploy(f, false);
        } else if (t >= CFG_BACKUP_DEPLOY_MS) {
            deploy(f, true);
        }
        break;
    }

    case FLIGHT_DEPLOYED:
        break;
    }

    out.state = f->state;
    out.servo_release = f->state == FLIGHT_DEPLOYED;
    out.log_active = f->state >= FLIGHT_ASCENT && now - f->launch_ms < CFG_LOG_MS;
    out.timer_deploy = f->timer_deploy;
    out.height_m = f->height_m;
    out.apogee_m = f->apogee.max_h;
    return out;
}

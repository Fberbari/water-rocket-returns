/* Flight state machine. No HAL: time and sensor values come in through
 * flight_in_t, servo and beep requests go out through flight_out_t. */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "apogee.h"

typedef enum {
    FLIGHT_IDLE,        /* servo locked, can't launch */
    FLIGHT_ARMED,       /* watching for launch, updating the ground pressure */
    FLIGHT_ASCENT,      /* watching for apogee, backup timer running */
    FLIGHT_DEPLOYED     /* servo released, apogee height final; until power-off */
} flight_state_t;

typedef enum { BEEP_NONE, BEEP_ARMED, BEEP_DISARMED, BEEP_ERROR } beep_t;

typedef struct {
    uint32_t now_ms;
    bool     button_down;       /* raw pin state, no debouncing needed */
    uint16_t battery_mv;
    bool     imu_new;           /* a valid IMU sample arrived since the last step */
    int32_t  accel_mg[3];
    bool     baro_new;          /* a valid barometer sample arrived since the last step */
    float    pressure_pa;
    float    temp_c;
} flight_in_t;

typedef struct {
    flight_state_t state;
    bool   servo_release;       /* false = hold the locked position */
    beep_t beep;                /* set for one step only */
    bool   erase_log;           /* set for one step only, when arming */
    bool   log_active;          /* record the flight: from launch for CFG_LOG_MS */
    bool   timer_deploy;        /* the backup timer, not the barometer, deployed */
    float  height_m;            /* latest height, unfiltered (for the log) */
    float  apogee_m;            /* highest reading so far; final once DEPLOYED */
} flight_out_t;

typedef struct {
    flight_state_t state;
    bool     timer_deploy;

    bool     button_held;       /* the last press hasn't been released yet */
    uint32_t button_ms;         /* when that press was last seen down */

    uint32_t imu_ms, baro_ms;   /* time of the last valid samples */
    bool     stale_warned;

    float    ground_sum;        /* average in progress */
    uint16_t ground_count;
    uint32_t ground_start_ms;
    bool     ground_ready;      /* at least one average finished */
    float    ground_latest_pa;  /* last finished average */
    float    ground_pa, ground_temp_c;  /* the one before it; frozen at launch */

    bool     accel_high;
    uint32_t accel_high_ms;
    uint32_t launch_ms;

    apogee_t apogee;
    float    height_m;
} flight_t;

void flight_init(flight_t *f);

/* Call on every main-loop pass that has a new sample, and at least every few ms. */
flight_out_t flight_step(flight_t *f, const flight_in_t *in);

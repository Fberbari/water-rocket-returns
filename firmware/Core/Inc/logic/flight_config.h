/* Tunable flight constants. See docs/PROJECT_CONTEXT.md for the reasoning.
 * Values marked [ROCKET] depend on mass / nozzle / pressure: revisit them
 * (and re-run `make test`) when the rocket changes. */
#pragma once

/* Arming */
#define CFG_BUTTON_LOCKOUT_MS   2000u   /* ignore the button after each press */
#define CFG_MIN_BATTERY_MV      7400u
#define CFG_SENSOR_STALE_MS     1000u   /* no valid sample for this long = failed */

/* Launch detection (IMU) */
#define CFG_LAUNCH_MG           3000    /* total acceleration, milli-g */
#define CFG_LAUNCH_HOLD_MS      30u

/* Flight timing, all measured from launch */
#define CFG_APOGEE_LOCKOUT_MS   500u    /* no apogee decision before this */
#define CFG_BACKUP_DEPLOY_MS    3500u   /* [ROCKET] later than the latest expected apogee */
#define CFG_LOG_MS              30000u  /* stop logging: covers the whole descent */

/* Apogee: this far below the maximum, for this long */
#define CFG_APOGEE_DROP_M       2.0f
#define CFG_APOGEE_HOLD_S       0.1f

/* Barometer readings outside this range are discarded */
#define CFG_PRESSURE_MIN_PA     30000.0f
#define CFG_PRESSURE_MAX_PA     120000.0f

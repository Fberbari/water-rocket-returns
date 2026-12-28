#pragma once

#include <stdbool.h>

/* Reset the sensor and load its calibration data. False = failed. */
bool ms5611_init(void);

/* Collect the conversion started by the previous call and start the next one.
 * Never waits, so calls must be 10 ms apart (a conversion takes up to 9.04 ms).
 * True = new pressure (Pa) and temperature (deg C). One call in 10 returns
 * false because it measured temperature instead. */
bool ms5611_update(float *pressure_pa, float *temp_c);

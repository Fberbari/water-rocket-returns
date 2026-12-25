#pragma once

#include <stdbool.h>

/* Reset the sensor and load its calibration data. False = failed. */
bool ms5611_init(void);

/* Measure pressure (Pa) and temperature (deg C). Blocks for about 20 ms.
 * False = failed or bad reading. */
bool ms5611_read(float *pressure_pa, float *temp_c);

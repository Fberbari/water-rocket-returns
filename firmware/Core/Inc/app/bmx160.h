#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Check the chip ID and start the accelerometer at +/-16 g. False = failed. */
bool bmx160_init(void);

/* Latest acceleration on x, y, z in mg (1000 = 1 g). False = read failed. */
bool bmx160_read_accel(int16_t accel_mg[3]);

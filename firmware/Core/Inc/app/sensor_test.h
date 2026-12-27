#pragma once

/* Bring-up check: start both sensors and print whether each one is OK */
void sensor_test_init(void);

/* Print one line of acceleration, pressure, temperature, battery voltage
 * and button state */
void sensor_test_print(void);

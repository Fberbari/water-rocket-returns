#pragma once

#include <stdint.h>

/* Calibrate the ADC; call once at boot */
void battery_init(void);

/* Battery voltage in mV, or 0 if the ADC does not answer */
uint32_t battery_read_mv(void);

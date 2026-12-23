/* MS5611 maths from the datasheet: no I2C here. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define MS5611_PROM_WORDS 8

/* prom[0..7] are the eight 16-bit PROM words; prom[1..6] = C1..C6. */
bool ms5611_prom_ok(const uint16_t prom[MS5611_PROM_WORDS]);

/* Compensated pressure (Pa) and temperature (deg C) from raw D1 / D2. */
void ms5611_compensate(const uint16_t prom[MS5611_PROM_WORDS], uint32_t d1, uint32_t d2,
                       float *pressure_pa, float *temp_c);

/* Call on every raw ADC result. False = throw it away. A bad read (0 or all
 * ones) can corrupt the following conversion, so that one is rejected too.
 * *discard_next starts false and is kept by the caller. */
bool ms5611_accept(bool *discard_next, uint32_t adc);

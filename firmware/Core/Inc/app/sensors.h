#pragma once

#include "flight.h"

/* Start both sensors and print whether each one is OK */
void sensors_init(void);

/* Call once per tick. Fills in every input of the flight logic. */
void sensors_read(flight_in_t *in);

/* Print the latest values, and how many IMU and barometer readings arrived
 * since the last print */
void sensors_print(const flight_in_t *in);

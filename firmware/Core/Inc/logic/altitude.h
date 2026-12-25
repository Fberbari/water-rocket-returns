#pragma once

/* Height (m) above the level where the pressure was ground_pa, for air at
 * temp_c. */
float altitude_m(float ground_pa, float pressure_pa, float temp_c);

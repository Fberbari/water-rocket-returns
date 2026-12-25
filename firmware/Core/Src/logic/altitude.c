#include "altitude.h"
#include <math.h>

#define R_OVER_G 29.2713f   /* dry air gas constant / gravity, m per kelvin */

float altitude_m(float ground_pa, float pressure_pa, float temp_c)
{
    /* Ideal gas law + weight of the air column, at constant temperature */
    return R_OVER_G * (temp_c + 273.15f) * logf(ground_pa / pressure_pa);
}

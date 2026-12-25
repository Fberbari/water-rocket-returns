#include "altitude.h"
#include "check.h"

int main(void)
{
    for (double tc = -25; tc <= 35; tc += 15)
        for (double h = -20; h <= 300; h += 10) {
            double p = 101325 * exp(-h / (29.2713 * (tc + 273.15)));
            CHECK_NEAR(altitude_m(101325.0f, (float)p, (float)tc), h, 0.005);
        }
    CHECK_NEAR(altitude_m(98000, 98000, 0), 0, 1e-6);
    return 0;
}

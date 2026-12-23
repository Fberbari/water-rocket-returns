/* Vertical flight model: C port of sim/rocket-sim.ipynb, sampled every 1 ms.
 * Rocket: 9 mm nozzle, 100 psi, 2 L chamber, 33 % water, Cd 0.5. */
#pragma once

#include <math.h>

#define SIM_PI 3.14159265358979
#define SIM_MAX_MS 12000
typedef struct {
    int n;                              /* samples until landing */
    double h[SIM_MAX_MS], v[SIM_MAX_MS], a[SIM_MAX_MS];
    double apogee_m, apogee_s, burn_s;
} sim_t;

static void sim_rates(const double s[3], double mass, int burning, double d[3])
{
    const double vol = 0.002, gauge = 100 * 6894.757, atm = 101325, dn = 0.009;
    double air0 = vol * 0.67, air = vol - s[2] / 1000;
    double dp = burning ? fmax((atm + gauge) * pow(air0 / air, 1.4) - atm, 0) : 0;
    double drag = 0.5 * 1.225 * 0.5 * SIM_PI / 4 * 0.09 * 0.09;
    double a = (SIM_PI / 2 * dn * dn * dp - drag * s[1] * fabs(s[1])) / (mass + s[2]) - 9.81;
    if (s[0] <= 0 && s[1] <= 0 && a < 0) a = 0;
    d[0] = s[1]; d[1] = a; d[2] = -SIM_PI / 4 * dn * dn * sqrt(2 * 1000 * dp);
}

static void sim_run(sim_t *r, double mass)
{
    double s[3] = {0, 0, 1000 * 0.002 * 0.33};
    const double dt = 1e-4;
    int burning = 1;
    r->n = 0; r->apogee_m = 0; r->apogee_s = 0; r->burn_s = 0;
    for (long i = 0; r->n < SIM_MAX_MS; i++) {
        double k[4][3], x[3];
        if (burning && s[2] <= 1e-6) { burning = 0; r->burn_s = i * dt; }
        sim_rates(s, mass, burning, k[0]);
        if (i % 10 == 0) {
            r->h[r->n] = s[0]; r->v[r->n] = s[1]; r->a[r->n] = k[0][1]; r->n++;
        }
        if (s[0] > r->apogee_m) { r->apogee_m = s[0]; r->apogee_s = i * dt; }
        for (int j = 1; j < 4; j++) {
            for (int q = 0; q < 3; q++) x[q] = s[q] + (j == 3 ? dt : dt / 2) * k[j - 1][q];
            sim_rates(x, mass, burning, k[j]);
        }
        for (int q = 0; q < 3; q++) s[q] += dt / 6 * (k[0][q] + 2 * k[1][q] + 2 * k[2][q] + k[3][q]);
        if (s[2] < 0) s[2] = 0;
        if (i > 1000 && s[0] <= 0) break;
    }
}

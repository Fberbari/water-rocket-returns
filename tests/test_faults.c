/* Replays simulated flights with sensor faults through the real state machine.
 * Fault sizes are guesses: replace them with recorded data once we have some. */
#include "check.h"
#include "flight.h"
#include "sim.h"

#define FLIGHTS 1000
#define PAD_MS 5000

typedef enum { CLEAN, PORT_ERROR, GLITCH, PULSE, BLOCKED, LAG, LAUNCH_GLITCH } kind_t;
typedef struct { const char *name; kind_t kind; double size; int ms; bool limit; } fault_t;

/* limit = known weakness of the simple apogee rule: reported, not required.
 * Every other fault must never deploy early. */
static const fault_t faults[] = {
    {"clean",               CLEAN,         0,    0,   false},
    {"suction Cp -0.2",     PORT_ERROR,   -0.2,  0,   false},
    {"ram air Cp +0.2",     PORT_ERROR,    0.2,  0,   false},
    {"low 30 m glitches",   GLITCH,       -30,   20,  false},
    {"glitch at launch",    LAUNCH_GLITCH, 30,   20,  false},
    {"+1 m for 300 ms",     PULSE,         1,    300, false},
    {"-10 m for 80 ms",     PULSE,        -10,   80,  false},
    {"vent blocked 300 ms", BLOCKED,       0,    300, false},
    {"vent blocked 600 ms", BLOCKED,       0,    600, false},
    {"vent lag 100 ms",     LAG,           0,    100, false},
    {"high 30 m glitches",  GLITCH,        30,   20,  true},
    {"+3 m for 100 ms",     PULSE,         3,    100, true},
    {"+10 m for 100 ms",    PULSE,         10,   100, true},
    {"-10 m for 300 ms",    PULSE,        -10,   300, true},
};

static uint32_t rng = 1;
static double uniform(double lo, double hi)
{
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return lo + (hi - lo) * (rng / 4294967296.0);
}
static double gauss(void)
{
    double s = 0;
    for (int i = 0; i < 12; i++) s += uniform(0, 1);
    return s - 6;
}

static sim_t sim;

/* Returns deployment time relative to true apogee, in seconds. */
static double fly(const fault_t *ft, bool *timer, double *apogee_m)
{
    flight_t f;
    flight_in_t in = {0};
    double turb = 0, lag = 0, held = 0;
    bool holding = false;
    int t0 = (int)uniform(200, sim.apogee_s * 1000 - 100), phase = (int)uniform(0, 10);
    int gl[4], sign = uniform(0, 1) < 0.5 ? -1 : 1;
    for (int i = 0; i < 4; i++) gl[i] = (int)uniform(200, sim.apogee_s * 1000 - 100);

    flight_init(&f);
    in.battery_mv = 8200;
    in.temp_c = 0;
    for (int ms = 0; ms < PAD_MS + sim.n; ms++) {
        if (ms % 10 != phase) {
            continue;                   /* the firmware runs every 10 ms */
        }
        int t = ms - PAD_MS;
        double h = t < 0 ? 0 : sim.h[t], v = t < 0 ? 0 : sim.v[t], a = t < 0 ? 0 : sim.a[t];
        in.now_ms = (uint32_t)ms;
        in.button_down = ms >= 2000 && ms < 2100;
        in.imu_new = true;
        double g = (a / 9.81 + 1) * 1000 + uniform(-100, 100);
        in.accel_mg[2] = (int32_t)fmax(-16000, fmin(16000, g));     /* +/-16 g clipping */

        in.baro_new = ms / 10 % 10 != 0;   /* one in 10 measures temperature */
        if (in.baro_new) {
            double x = h;
            bool active = t >= t0 && t < t0 + ft->ms;
            if (ft->kind == PORT_ERROR) x -= ft->size * v * v / 19.62;
            if (ft->kind == LAG) x = lag += (h - lag) * 10.0 / (ft->ms + 10.0);
            turb += -0.2 * turb + 0.01 * fabs(v) * sqrt(0.4) * gauss();
            x += turb;
            if (ft->kind == PULSE && active) x += ft->size;
            if (ft->kind == BLOCKED && active) {
                if (!holding) { held = x; holding = true; }
                x = held;
            }
            if (ft->kind == GLITCH)
                for (int i = 0; i < 4; i++)
                    if (t >= gl[i] && t < gl[i] + ft->ms) { x += ft->size; break; }
            if (ft->kind == LAUNCH_GLITCH && t >= 30 && t < 30 + ft->ms) x += sign * ft->size;
            x += 0.12 * gauss();
            in.pressure_pa = (float)(100000 * exp(-x / (29.2713 * 273.15)));
        }
        flight_out_t out = flight_step(&f, &in);
        if (out.servo_release) {
            *timer = out.timer_deploy;
            *apogee_m = out.apogee_m;
            return t * 0.001 - sim.apogee_s;
        }
    }
    CHECK(!"parachute never deployed");
    return 0;
}

int main(void)
{
    /* The C port agrees with the notebook */
    sim_run(&sim, 0.32);
    CHECK_NEAR(sim.apogee_m, 35.1, 0.2);
    CHECK_NEAR(sim.apogee_s, 2.84, 0.02);
    CHECK_NEAR(sim.burn_s, 0.47, 0.005);

    /* The planned 320 g rocket, about +/-20 %. Outside this range the backup timer
     * (CFG_BACKUP_DEPLOY_MS) no longer suits the flight. */
    const double masses[] = {0.26, 0.32, 0.39};
    for (int m = 0; m < 3; m++) {
        sim_run(&sim, masses[m]);
        printf("%.0f g, apogee %.1f m at %.2f s\n", masses[m] * 1000, sim.apogee_m, sim.apogee_s);
        for (size_t i = 0; i < sizeof faults / sizeof faults[0]; i++) {
            int early = 0, timers = 0;
            double worst = -9, sum = 0, herr = 0;
            rng = 12345;
            for (int n = 0; n < FLIGHTS; n++) {
                bool timer;
                double peak, d = fly(&faults[i], &timer, &peak);
                early += d < 0; timers += timer; sum += d;
                if (d > worst) worst = d;
                if (fabs(peak - sim.apogee_m) > herr) herr = fabs(peak - sim.apogee_m);
            }
            printf("  %-20s%s early %5.1f%%  timer %5.1f%%  mean %+.2f s  latest %+.2f s  peak error <= %.1f m\n",
                   faults[i].name, faults[i].limit ? " (limit)" : "        ", 100.0 * early / FLIGHTS, 100.0 * timers / FLIGHTS,
                   sum / FLIGHTS, worst, herr);
            fflush(stdout);
            if (!faults[i].limit) CHECK(early == 0);
            CHECK(worst < 1.3);
            if (faults[i].kind == CLEAN) CHECK(herr < 1.0);
            /* Lighter rockets reach apogee later, close to the backup timer. */
            if (faults[i].kind == CLEAN && masses[m] == 0.32) CHECK(timers == 0);
        }
    }
    return 0;
}

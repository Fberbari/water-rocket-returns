/* State machine rules: arming, launch detection, timer, logging. */
#include <string.h>
#include "check.h"
#include "flight.h"

static flight_t f;
static flight_in_t in;
static flight_out_t out;
static int beeps[4], erases;
static bool imu_on, baro_on;
static double height;

static void run(int ms)
{
    for (int i = 0; i < ms; i++) {
        in.now_ms++;
        in.imu_new = imu_on;
        in.baro_new = baro_on && in.now_ms % 10 == 0;
        in.pressure_pa = (float)(100000 * exp(-height / (29.2713 * 273.15)));
        out = flight_step(&f, &in);
        beeps[out.beep]++;
        erases += out.erase_log;
        CHECK(out.servo_release == (out.state == FLIGHT_DEPLOYED));
    }
}
static void press(int ms) { in.button_down = true; run(ms); in.button_down = false; }
static void bounce(void)
{
    for (int i = 0; i < 6; i++) { in.button_down = !in.button_down; run(2); }
}
static void boot(uint32_t t0)
{
    flight_init(&f);
    memset(&in, 0, sizeof in);
    memset(beeps, 0, sizeof beeps);
    erases = 0;
    in.now_ms = t0; in.battery_mv = 8200; in.accel_mg[2] = 1000;
    imu_on = baro_on = true; height = 0;
    run(3000);
}
static void arm(void) { press(100); run(2500); CHECK(out.state == FLIGHT_ARMED); }
static void launch(void)
{
    in.accel_mg[2] = 8000; run(40);
    CHECK(out.state == FLIGHT_ASCENT);
    run(300); in.accel_mg[2] = 0;
}

int main(void)
{
    /* Boot: idle, locked, silent */
    boot(0);
    CHECK(out.state == FLIGHT_IDLE && !out.servo_release);
    CHECK(beeps[BEEP_ARMED] + beeps[BEEP_DISARMED] + beeps[BEEP_ERROR] == 0);

    /* Arm, ignored press inside 2 s, disarm */
    press(100);
    CHECK(out.state == FLIGHT_ARMED && beeps[BEEP_ARMED] == 1 && erases == 1);
    run(1000); press(100);
    CHECK(out.state == FLIGHT_ARMED);
    run(1500); press(100);
    CHECK(out.state == FLIGHT_IDLE && beeps[BEEP_DISARMED] == 1);

    /* Bouncy contacts and a 5 s hold are still one press */
    boot(0);
    in.button_down = true; run(1); bounce(); run(5000);
    in.button_down = false; run(1); bounce(); run(3000);
    CHECK(out.state == FLIGHT_ARMED && beeps[BEEP_ARMED] == 1 && beeps[BEEP_DISARMED] == 0);

    /* Button held through boot does nothing */
    flight_init(&f); in.button_down = true; run(3000);
    CHECK(out.state == FLIGHT_IDLE);

    /* Refuse to arm: battery, IMU, barometer */
    boot(0); in.battery_mv = 7399; press(100);
    CHECK(out.state == FLIGHT_IDLE && beeps[BEEP_ERROR] == 1 && erases == 0);
    boot(0); imu_on = false; run(1100); press(100);
    CHECK(out.state == FLIGHT_IDLE && beeps[BEEP_ERROR] == 1);
    boot(0); baro_on = false; run(1100); press(100);
    CHECK(out.state == FLIGHT_IDLE && beeps[BEEP_ERROR] == 1);

    /* Sensors that never worked since power-up */
    for (int i = 0; i < 2; i++) {
        boot(0); flight_init(&f); in.now_ms = 0;
        imu_on = i != 0; baro_on = i == 0;
        for (int k = 0; k < 40; k++) { press(60); run(60); }
        CHECK(out.state == FLIGHT_IDLE && beeps[BEEP_ARMED] == 0 && beeps[BEEP_ERROR] >= 1);
    }

    /* A sensor dying while armed: one warning, still armed */
    boot(0); arm(); baro_on = false; run(5000);
    CHECK(out.state == FLIGHT_ARMED && beeps[BEEP_ERROR] == 1);

    /* Not armed: launch acceleration does nothing */
    boot(0); in.accel_mg[2] = 8000; run(5000);
    CHECK(out.state == FLIGHT_IDLE);

    /* Armed: short knock and 2.9 g are ignored; any axis launches */
    boot(0); arm();
    in.accel_mg[2] = 16000; run(25); in.accel_mg[2] = 1000; run(100);
    in.accel_mg[2] = 2900; run(1000); in.accel_mg[2] = 1000;
    CHECK(out.state == FLIGHT_ARMED);
    in.accel_mg[0] = -8000; run(40);
    CHECK(out.state == FLIGHT_ASCENT);

    /* Dead barometer: the timer deploys 3.5 s after launch, logging stops at 30 s, and
     * nothing undoes it. Also run across the 32-bit millisecond wrap. */
    uint32_t starts[] = {0, 0xFFFFFFFFu - 7000u};
    for (int i = 0; i < 2; i++) {
        boot(starts[i]); arm(); baro_on = false;
        CHECK(!out.log_active);
        launch(); run(3100);
        CHECK(out.state == FLIGHT_ASCENT && out.log_active);
        run(100);
        CHECK(out.state == FLIGHT_DEPLOYED && out.timer_deploy);
        run(26000);
        CHECK(out.log_active);
        run(1000);
        CHECK(!out.log_active);
        press(100); run(3000); press(100); in.accel_mg[2] = 8000; run(60000);
        CHECK(out.state == FLIGHT_DEPLOYED && !out.log_active);
    }

    /* Ground pressure drifts by 5 m while pressurising: height still reads ~0 */
    boot(0); arm();
    for (int i = 0; i < 300; i++) { height = 5.0 * i / 300; run(1000); }
    run(3000);
    CHECK_NEAR(out.height_m, 0, 0.1);

    /* ...and it is frozen at launch */
    launch(); height += 20; run(3300);
    CHECK_NEAR(out.height_m, 20, 0.2);
    return 0;
}

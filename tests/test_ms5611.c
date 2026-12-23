#include "check.h"
#include "ms5611_calc.h"

int main(void)
{
    /* Worked example from the datasheet */
    const uint16_t c[8] = {0, 40127, 36924, 23317, 23282, 33464, 28312, 0};
    float p, t;
    ms5611_compensate(c, 9085466, 8569150, &p, &t);
    CHECK_NEAR(t, 20.07, 0.006);
    CHECK_NEAR(p, 100009, 1.0);

    /* Below 20 C and below -15 C, against the datasheet formula in doubles
     * (TEMP is a whole number of 0.01 C there, which matters when very cold) */
    const uint32_t d2s[] = {8000000, 7300000, 6800000};
    for (int i = 0; i < 3; i++) {
        double d1 = 9085466, dt = d2s[i] - c[5] * 256.0, T = 2000 + trunc(dt * c[6] / 8388608);
        double off = c[2] * 65536.0 + c[4] * dt / 128, sens = c[1] * 32768.0 + c[3] * dt / 256;
        double off2 = 5 * pow(T - 2000, 2) / 2, sens2 = 5 * pow(T - 2000, 2) / 4;
        CHECK(T < 2000);
        if (T < -1500) { off2 += 7 * pow(T + 1500, 2); sens2 += 11 * pow(T + 1500, 2) / 2; }
        if (i == 2) CHECK(T < -1500);
        ms5611_compensate(c, 9085466, d2s[i], &p, &t);
        CHECK_NEAR(t, (T - dt * dt / 2147483648.0) / 100, 0.011);
        CHECK_NEAR(p, (d1 * (sens - sens2) / 2097152 - (off - off2)) / 32768, 0.1);
    }

    /* PROM CRC: example from AN520, then corrupted, then a dead bus */
    uint16_t prom[8] = {0x3132, 0x3334, 0x3536, 0x3738, 0x3940, 0x4142, 0x4344, 0x450B};
    CHECK(ms5611_prom_ok(prom));
    prom[3] ^= 0x0100;
    CHECK(!ms5611_prom_ok(prom));
    const uint16_t zeros[8] = {0};
    CHECK(!ms5611_prom_ok(zeros));

    /* A bad read is dropped together with the one after it */
    bool d = false;
    CHECK(ms5611_accept(&d, 9000000));
    CHECK(!ms5611_accept(&d, 0));
    CHECK(!ms5611_accept(&d, 9000000));
    CHECK(ms5611_accept(&d, 9000000));
    CHECK(!ms5611_accept(&d, 0xFFFFFF));
    CHECK(!ms5611_accept(&d, 9000000));
    CHECK(ms5611_accept(&d, 9000000));
    return 0;
}

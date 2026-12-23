#include "ms5611_calc.h"

/* All values below are fixed by the MS5611 datasheet and application note
 * AN520 (the CRC). They are not for tuning. */
#define POW2(n) ((int64_t)1 << (n))

/* Where each calibration value sits in the PROM (C1..C6 in the datasheet) */
#define PROM_SENS           1       /* C1: pressure sensitivity */
#define PROM_OFF            2       /* C2: pressure offset */
#define PROM_TCS            3       /* C3: temperature coefficient of sensitivity */
#define PROM_TCO            4       /* C4: temperature coefficient of offset */
#define PROM_TREF           5       /* C5: reference temperature */
#define PROM_TEMPSENS       6       /* C6: temperature coefficient of temperature */
#define PROM_CRC            7       /* CRC in the lowest 4 bits */

/* Fixed-point scaling of each term */
#define TREF_SCALE          POW2(8)
#define TEMPSENS_SCALE      POW2(23)
#define OFF_SCALE           POW2(16)
#define TCO_SCALE           POW2(7)
#define SENS_SCALE          POW2(15)
#define TCS_SCALE           POW2(8)
#define D1_SCALE            POW2(21)
#define PRESSURE_SCALE      POW2(15)
#define T2_SCALE            POW2(31)

/* Temperatures are in 0.01 deg C */
#define TEMP_PER_DEG_C      100
#define TEMP_REFERENCE      2000    /* 20 C: second-order correction below this */
#define TEMP_VERY_LOW       (-1500) /* -15 C: extra correction below this */

/* Second-order correction factors, as numerator / denominator */
#define OFF2_LOW_NUM        5
#define OFF2_LOW_DEN        2
#define SENS2_LOW_NUM       5
#define SENS2_LOW_DEN       4
#define OFF2_VERY_LOW       7
#define SENS2_VERY_LOW_NUM  11
#define SENS2_VERY_LOW_DEN  2

/* CRC-4 */
#define PROM_BYTES          (2 * MS5611_PROM_WORDS)
#define CRC_POLYNOMIAL      0x3000u
#define CRC_TOP_BIT         0x8000u
#define CRC_RESULT_SHIFT    12
#define CRC_MASK            0x000Fu
#define HIGH_BYTE_MASK      0xFF00u
#define LOW_BYTE_MASK       0x00FFu
#define BITS_PER_BYTE       8

/* Raw ADC values that mean the read failed */
#define ADC_NOT_READY       0u          /* read too early, or no conversion */
#define ADC_BUS_STUCK_HIGH  0xFFFFFFu   /* all 24 bits set */

bool ms5611_prom_ok(const uint16_t prom[MS5611_PROM_WORDS])
{
    uint16_t rem = 0;
    bool all_zero = true;       /* a dead bus: its CRC would look valid */

    for (int i = 0; i < PROM_BYTES; i++) {
        uint16_t word = prom[i / 2];
        if (word != 0) {
            all_zero = false;
        }
        if (i / 2 == PROM_CRC) {
            word &= HIGH_BYTE_MASK;     /* the CRC byte itself counts as zero */
        }

        if (i % 2 == 0) {
            rem ^= word >> BITS_PER_BYTE;
        } else {
            rem ^= word & LOW_BYTE_MASK;
        }

        for (int bit = 0; bit < BITS_PER_BYTE; bit++) {
            if (rem & CRC_TOP_BIT) {
                rem = (uint16_t)((rem << 1) ^ CRC_POLYNOMIAL);
            } else {
                rem = (uint16_t)(rem << 1);
            }
        }
    }
    return !all_zero && (rem >> CRC_RESULT_SHIFT) == (prom[PROM_CRC] & CRC_MASK);
}

void ms5611_compensate(const uint16_t prom[MS5611_PROM_WORDS], uint32_t d1, uint32_t d2,
                       float *pressure_pa, float *temp_c)
{
    /* dt = difference from the reference temperature, in raw ADC units */
    int64_t dt = (int64_t)d2 - prom[PROM_TREF] * TREF_SCALE;
    int64_t temp = TEMP_REFERENCE + dt * prom[PROM_TEMPSENS] / TEMPSENS_SCALE;
    int64_t off = prom[PROM_OFF] * OFF_SCALE + dt * prom[PROM_TCO] / TCO_SCALE;
    int64_t sens = prom[PROM_SENS] * SENS_SCALE + dt * prom[PROM_TCS] / TCS_SCALE;

    if (temp < TEMP_REFERENCE) {
        int64_t low = temp - TEMP_REFERENCE;
        int64_t t2 = dt * dt / T2_SCALE;
        int64_t off2 = OFF2_LOW_NUM * low * low / OFF2_LOW_DEN;
        int64_t sens2 = SENS2_LOW_NUM * low * low / SENS2_LOW_DEN;

        if (temp < TEMP_VERY_LOW) {
            int64_t very_low = temp - TEMP_VERY_LOW;
            off2 += OFF2_VERY_LOW * very_low * very_low;
            sens2 += SENS2_VERY_LOW_NUM * very_low * very_low / SENS2_VERY_LOW_DEN;
        }
        temp -= t2;
        off -= off2;
        sens -= sens2;
    }

    /* Convert to float before the last division to keep the fraction: 1 Pa is
     * already 8 cm of height. */
    *pressure_pa = (float)(d1 * sens / D1_SCALE - off) / (float)PRESSURE_SCALE;
    *temp_c = (float)temp / (float)TEMP_PER_DEG_C;
}

bool ms5611_accept(bool *discard_next, uint32_t adc)
{
    bool bad = (adc == ADC_NOT_READY || adc >= ADC_BUS_STUCK_HIGH);
    bool accept = !bad && !*discard_next;
    *discard_next = bad;
    return accept;
}

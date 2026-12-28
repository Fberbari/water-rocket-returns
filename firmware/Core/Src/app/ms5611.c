#include "app/ms5611.h"

#include "i2c.h"
#include "ms5611_calc.h"

#define MS5611_ADDR    (0x77u << 1)     /* HAL wants the address shifted */
#define I2C_TIMEOUT_MS 5u

#define CMD_RESET            0x1Eu
#define CMD_CONVERT_PRESSURE 0x48u      /* D1, highest resolution (OSR 4096) */
#define CMD_CONVERT_TEMP     0x58u      /* D2, highest resolution (OSR 4096) */
#define CMD_READ_ADC         0x00u
#define CMD_READ_PROM        0xA0u      /* word n is at 0xA0 + 2n */

#define RESET_WAIT_MS   10u
#define TEMP_EVERY      10u             /* one conversion in 10 is temperature */

static uint16_t prom[MS5611_PROM_WORDS];
static bool discard_next;

static bool send_command(uint8_t command)
{
    return HAL_I2C_Master_Transmit(&hi2c1, MS5611_ADDR, &command, 1, I2C_TIMEOUT_MS) == HAL_OK;
}

static bool read_bytes(uint8_t command, uint8_t *data, uint16_t count)
{
    return send_command(command) &&
           HAL_I2C_Master_Receive(&hi2c1, MS5611_ADDR, data, count, I2C_TIMEOUT_MS) == HAL_OK;
}

/* Read the finished conversion. False = failed, or not ready yet. */
static bool read_adc(uint32_t *adc)
{
    uint8_t data[3];

    if (!read_bytes(CMD_READ_ADC, data, sizeof data)) {
        return false;
    }
    *adc = ((uint32_t)data[0] << 16) | ((uint32_t)data[1] << 8) | data[2];
    return ms5611_accept(&discard_next, *adc);
}

bool ms5611_init(void)
{
    if (!send_command(CMD_RESET)) {
        return false;
    }
    HAL_Delay(RESET_WAIT_MS);

    for (uint8_t i = 0; i < MS5611_PROM_WORDS; i++) {
        uint8_t data[2];
        if (!read_bytes((uint8_t)(CMD_READ_PROM + 2u * i), data, sizeof data)) {
            return false;
        }
        prom[i] = (uint16_t)((data[0] << 8) | data[1]);
    }
    return ms5611_prom_ok(prom);
}

bool ms5611_update(float *pressure_pa, float *temp_c)
{
    static uint8_t running;         /* conversion started last time, 0 = none */
    static uint8_t count;           /* position in the temperature cycle */
    static uint32_t temp_adc;       /* latest temperature, 0 = none yet */
    uint32_t adc;

    uint8_t finished = running;
    bool ok = finished != 0 && read_adc(&adc);

    uint8_t next = count == 0 ? CMD_CONVERT_TEMP : CMD_CONVERT_PRESSURE;
    running = send_command(next) ? next : 0;
    count = (uint8_t)((count + 1u) % TEMP_EVERY);

    if (!ok) {
        return false;
    }
    if (finished == CMD_CONVERT_TEMP) {
        temp_adc = adc;
        return false;
    }
    if (temp_adc == 0) {
        return false;
    }
    ms5611_compensate(prom, adc, temp_adc, pressure_pa, temp_c);
    return true;
}

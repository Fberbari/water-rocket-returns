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
#define CONVERT_WAIT_MS 10u             /* datasheet maximum is 9.04 ms */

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

static bool convert(uint8_t command, uint32_t *adc)
{
    uint8_t data[3];

    if (!send_command(command)) {
        return false;
    }
    HAL_Delay(CONVERT_WAIT_MS);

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

bool ms5611_read(float *pressure_pa, float *temp_c)
{
    uint32_t d1;
    uint32_t d2;

    if (!convert(CMD_CONVERT_PRESSURE, &d1) || !convert(CMD_CONVERT_TEMP, &d2)) {
        return false;
    }
    ms5611_compensate(prom, d1, d2, pressure_pa, temp_c);
    return true;
}

#include "app/bmx160.h"

#include "i2c.h"

#define BMX160_ADDR    (0x68u << 1)     /* HAL wants the address shifted */
#define I2C_TIMEOUT_MS 5u

#define REG_CHIP_ID     0x00u
#define REG_ACCEL_DATA  0x12u           /* x, y, z: 16-bit, low byte first */
#define REG_ACCEL_CONF  0x40u
#define REG_ACCEL_RANGE 0x41u
#define REG_COMMAND     0x7Eu

#define CHIP_ID           0xD8u
#define CMD_SOFT_RESET    0xB6u
#define CMD_ACCEL_ON      0x11u
#define ACCEL_CONF_100_HZ 0x28u
#define ACCEL_RANGE_16G   0x0Cu

#define RESET_WAIT_MS    15u
#define ACCEL_ON_WAIT_MS 50u

#define COUNTS_PER_G 2048               /* at +/-16 g */

static bool write_reg(uint8_t reg, uint8_t value)
{
    return HAL_I2C_Mem_Write(&hi2c1, BMX160_ADDR, reg, I2C_MEMADD_SIZE_8BIT,
                             &value, 1, I2C_TIMEOUT_MS) == HAL_OK;
}

static bool read_regs(uint8_t reg, uint8_t *data, uint16_t count)
{
    return HAL_I2C_Mem_Read(&hi2c1, BMX160_ADDR, reg, I2C_MEMADD_SIZE_8BIT,
                            data, count, I2C_TIMEOUT_MS) == HAL_OK;
}

bool bmx160_init(void)
{
    uint8_t value = 0;

    if (!write_reg(REG_COMMAND, CMD_SOFT_RESET)) {
        return false;
    }
    HAL_Delay(RESET_WAIT_MS);

    if (!read_regs(REG_CHIP_ID, &value, 1) || value != CHIP_ID) {
        return false;
    }

    if (!write_reg(REG_COMMAND, CMD_ACCEL_ON)) {
        return false;
    }
    HAL_Delay(ACCEL_ON_WAIT_MS);

    if (!write_reg(REG_ACCEL_CONF, ACCEL_CONF_100_HZ) ||
        !write_reg(REG_ACCEL_RANGE, ACCEL_RANGE_16G)) {
        return false;
    }

    /* Read the range back: a wrong range would scale every reading wrongly */
    return read_regs(REG_ACCEL_RANGE, &value, 1) && value == ACCEL_RANGE_16G;
}

bool bmx160_read_accel(int16_t accel_mg[3])
{
    uint8_t data[6];

    if (!read_regs(REG_ACCEL_DATA, data, sizeof data)) {
        return false;
    }
    for (int i = 0; i < 3; i++) {
        int16_t counts = (int16_t)(data[2 * i] | (data[2 * i + 1] << 8));
        accel_mg[i] = (int16_t)((int32_t)counts * 1000 / COUNTS_PER_G);
    }
    return true;
}

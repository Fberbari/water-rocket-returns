#include "app/i2c_scan.h"

#include <stdint.h>
#include <stdio.h>

#include "app/serial.h"
#include "i2c.h"

/* 7-bit addresses outside this range are reserved by the I2C standard */
#define FIRST_ADDR 0x08u
#define LAST_ADDR  0x77u

#define SCAN_TRIES      2u
#define SCAN_TIMEOUT_MS 5u

#define SCL_PIN GPIO_PIN_9      /* PA9 */
#define SDA_PIN GPIO_PIN_10     /* PA10 */

void i2c_scan(void)
{
    char line[40];
    unsigned found = 0;

    /* Both lines must rest high; a 0 means a short or a missing pull-up */
    snprintf(line, sizeof line, "i2c_idle scl=%d sda=%d\r\n",
             (int)HAL_GPIO_ReadPin(GPIOA, SCL_PIN),
             (int)HAL_GPIO_ReadPin(GPIOA, SDA_PIN));
    serial_print(line);

    for (uint16_t addr = FIRST_ADDR; addr <= LAST_ADDR; addr++) {
        /* HAL wants the 7-bit address shifted left by one */
        if (HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(addr << 1), SCAN_TRIES, SCAN_TIMEOUT_MS) == HAL_OK) {
            snprintf(line, sizeof line, "i2c_found=0x%02X\r\n", (unsigned)addr);
            serial_print(line);
            found++;
        }
    }

    snprintf(line, sizeof line, "i2c_count=%u\r\n", found);
    serial_print(line);
}

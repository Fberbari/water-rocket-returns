#include "app/sensor_test.h"

#include <math.h>
#include <stdio.h>

#include "app/battery.h"
#include "app/bmx160.h"
#include "app/ms5611.h"
#include "app/serial.h"
#include "main.h"

void sensor_test_init(void)
{
    serial_print(bmx160_init() ? "imu=ok\r\n" : "imu=FAIL\r\n");
    serial_print(ms5611_init() ? "baro=ok\r\n" : "baro=FAIL\r\n");
}

void sensor_test_print(void)
{
    char line[64];
    int16_t accel_mg[3];
    float pressure_pa;
    float temp_c;

    if (bmx160_read_accel(accel_mg)) {
        snprintf(line, sizeof line, "ax_mg=%d ay_mg=%d az_mg=%d ",
                 accel_mg[0], accel_mg[1], accel_mg[2]);
        serial_print(line);
    } else {
        serial_print("imu=FAIL ");
    }

    if (ms5611_read(&pressure_pa, &temp_c)) {
        /* Integers only: printing floats would cost a lot of flash */
        snprintf(line, sizeof line, "p_pa=%ld temp_cC=%ld ",
                 lroundf(pressure_pa), lroundf(temp_c * 100.0f));
        serial_print(line);
    } else {
        serial_print("baro=FAIL ");
    }

    snprintf(line, sizeof line, "vbat_mv=%lu button=%s\r\n", (unsigned long)battery_read_mv(),
             HAL_GPIO_ReadPin(ARM_BUTTON_GPIO_Port, ARM_BUTTON_Pin) == GPIO_PIN_RESET ? "down" : "up");
    serial_print(line);
}

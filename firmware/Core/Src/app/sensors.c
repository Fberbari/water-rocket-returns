#include "app/sensors.h"

#include <math.h>
#include <stdio.h>

#include "app/battery.h"
#include "app/bmx160.h"
#include "app/ms5611.h"
#include "app/serial.h"
#include "main.h"

/* A sensor that failed its startup check may still answer, but with wrong
 * settings: its readings are never used, so the flight logic refuses to arm. */
static bool imu_ok;
static bool baro_ok;

static unsigned imu_count;
static unsigned baro_count;

void sensors_init(void)
{
    imu_ok = bmx160_init();
    baro_ok = ms5611_init();
    serial_print(imu_ok ? "imu=ok\r\n" : "imu=FAIL\r\n");
    serial_print(baro_ok ? "baro=ok\r\n" : "baro=FAIL\r\n");
}

void sensors_read(flight_in_t *in)
{
    int16_t accel_mg[3];

    in->now_ms = HAL_GetTick();

    in->baro_new = baro_ok && ms5611_update(&in->pressure_pa, &in->temp_c);
    if (in->baro_new) {
        baro_count++;
    }

    in->imu_new = imu_ok && bmx160_read_accel(accel_mg);
    if (in->imu_new) {
        imu_count++;
        for (int i = 0; i < 3; i++) {
            in->accel_mg[i] = accel_mg[i];
        }
    }

    in->battery_mv = (uint16_t)battery_read_mv();
    in->button_down = HAL_GPIO_ReadPin(ARM_BUTTON_GPIO_Port, ARM_BUTTON_Pin) == GPIO_PIN_RESET;
}

void sensors_print(const flight_in_t *in)
{
    char line[96];

    /* Integers only: printing floats would cost a lot of flash */
    snprintf(line, sizeof line, "imu_n=%u baro_n=%u ax=%ld ay=%ld az=%ld p=%ld temp_cC=%ld vbat=%u btn=%d\r\n",
             imu_count, baro_count, (long)in->accel_mg[0], (long)in->accel_mg[1], (long)in->accel_mg[2],
             lroundf(in->pressure_pa), lroundf(in->temp_c * 100.0f), in->battery_mv, in->button_down);
    serial_print(line);

    imu_count = 0;
    baro_count = 0;
}

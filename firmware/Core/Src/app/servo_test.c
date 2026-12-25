#include "app/servo_test.h"

#include <stdint.h>

#include "app/serial.h"
#include "tim.h"

/* TIM2 counts in 1 us steps and repeats every 20 ms (50 Hz) */
#define PULSE_MIN_US 1000u      /* 5 % of 20 ms */
#define PULSE_MAX_US 2000u      /* 10 % of 20 ms */

/* One step per PWM period: 50 steps x 20 ms = 1 s for the full range */
#define STEP_US 20u
#define STEP_MS 20u

static void set_pulse_us(uint32_t pulse_us)
{
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, pulse_us);
}

void servo_test_init(void)
{
    set_pulse_us(PULSE_MIN_US);
    HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
}

void servo_test_sweep(void)
{
    serial_print("servo_test=start\r\n");

    for (uint32_t pulse = PULSE_MIN_US; pulse < PULSE_MAX_US; pulse += STEP_US) {
        set_pulse_us(pulse);
        HAL_Delay(STEP_MS - 1u);    /* HAL_Delay waits 1 ms longer than asked */
    }
    serial_print("servo_test=max\r\n");

    for (uint32_t pulse = PULSE_MAX_US; pulse > PULSE_MIN_US; pulse -= STEP_US) {
        set_pulse_us(pulse);
        HAL_Delay(STEP_MS - 1u);
    }
    set_pulse_us(PULSE_MIN_US);

    serial_print("servo_test=done\r\n");
}

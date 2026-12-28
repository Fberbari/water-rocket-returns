#include "app/servo.h"

#include <stdint.h>

#include "app/serial.h"
#include "tim.h"

/* TIM2 counts in 1 us steps and repeats every 20 ms (50 Hz) */
/* Placeholders until the release mechanism exists. The sweep needs locked < released. */
#define LOCKED_US   1000u
#define RELEASED_US 2000u

/* One step per PWM period: 50 steps x 20 ms = 1 s for the full range */
#define STEP_US 20u
#define STEP_MS 20u

static void set_pulse_us(uint32_t pulse_us)
{
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, pulse_us);
}

void servo_init(void)
{
    set_pulse_us(LOCKED_US);
    HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
}

void servo_set_released(bool released)
{
    set_pulse_us(released ? RELEASED_US : LOCKED_US);
}

void servo_sweep(void)
{
    serial_print("servo_test=start\r\n");

    for (uint32_t pulse = LOCKED_US; pulse < RELEASED_US; pulse += STEP_US) {
        set_pulse_us(pulse);
        HAL_Delay(STEP_MS - 1u);    /* HAL_Delay waits 1 ms longer than asked */
    }
    serial_print("servo_test=released\r\n");

    for (uint32_t pulse = RELEASED_US; pulse > LOCKED_US; pulse -= STEP_US) {
        set_pulse_us(pulse);
        HAL_Delay(STEP_MS - 1u);
    }
    set_pulse_us(LOCKED_US);

    serial_print("servo_test=done\r\n");
}

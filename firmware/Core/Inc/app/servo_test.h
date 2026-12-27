#pragma once

/* Bring-up check for the servo on TIM2 channel 1 (50 Hz PWM). */

/* Start the PWM, holding the servo at 5 % duty */
void servo_test_init(void);

/* Sweep 5 % -> 10 % in 1 s, then back in 1 s. Blocks until done. */
void servo_test_sweep(void);

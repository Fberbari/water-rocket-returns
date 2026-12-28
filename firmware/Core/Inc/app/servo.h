#pragma once

#include <stdbool.h>

/* Parachute servo on TIM2 channel 1 (50 Hz PWM). */

/* Start the PWM in the locked position. Call first thing at boot. */
void servo_init(void);

/* Hold the released or the locked position */
void servo_set_released(bool released);

/* Bench test: locked -> released in 1 s, then back in 1 s. Blocks until done. */
void servo_sweep(void);

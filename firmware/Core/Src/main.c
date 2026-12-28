/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <math.h>
#include <stdio.h>

#include "app/battery.h"
#include "app/i2c_scan.h"
#include "app/sensors.h"
#include "app/serial.h"
#include "app/servo.h"
#include "beeper.h"
#include "flight.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define TICK_MS  10u
#define PRINT_MS 1000u

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void print_state(const flight_out_t *out)
{
  static const char *const names[] = {
    [FLIGHT_IDLE] = "IDLE",
    [FLIGHT_ARMED] = "ARMED",
    [FLIGHT_ASCENT] = "ASCENT",
    [FLIGHT_DEPLOYED] = "DEPLOYED",
  };
  char line[64];

  snprintf(line, sizeof line, "state=%s apogee_cm=%ld timer=%d\r\n",
           names[out->state], lroundf(out->apogee_m * 100.0f), out->timer_deploy);
  serial_print(line);
}

/* Bench tests over serial: "s" sweeps the servo once, "1" to "4" play a buzzer
 * pattern. Unless idle, commands are read and thrown away, so that none is
 * left waiting to move the servo later. */
static void run_bench_command(bool idle, beeper_t *beeper, uint32_t now_ms)
{
  uint8_t command = 0;

  /* Bytes that arrive while we are busy set the overrun flag, which blocks reception until cleared */
  __HAL_UART_CLEAR_OREFLAG(&huart2);
  if (HAL_UART_Receive(&huart2, &command, 1, 0) != HAL_OK || !idle) {
    return;
  }

  if (command == 's') {
    servo_sweep();
  } else if (command == '1') {
    beeper_play(beeper, BEEP_ARMED, now_ms);
  } else if (command == '2') {
    beeper_play(beeper, BEEP_DISARMED, now_ms);
  } else if (command == '3') {
    beeper_play(beeper, BEEP_ERROR, now_ms);
  } else if (command == '4') {
    beeper_play_height(beeper, 105.0f, now_ms);
  }
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  servo_init();
  battery_init();
  serial_print("\r\nboot=flight_computer git=" GIT_HASH "\r\n");
  i2c_scan();
  sensors_init();
  flight_in_t in = {0};
  flight_out_t out = {0};
  beeper_t beeper = {0};
  flight_t flight;
  flight_init(&flight);
  uint32_t last_tick_ms = HAL_GetTick();
  uint32_t last_print_ms = last_tick_ms;

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    if (HAL_GetTick() - last_tick_ms < TICK_MS) {
      continue;
    }
    last_tick_ms = HAL_GetTick();
    sensors_read(&in);
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin,
                      beeper_update(&beeper, in.now_ms) ? GPIO_PIN_SET : GPIO_PIN_RESET);

    flight_state_t old_state = out.state;
    out = flight_step(&flight, &in);
    servo_set_released(out.servo_release);
    beeper_play(&beeper, out.beep, in.now_ms);

    if (out.state != old_state) {
      print_state(&out);
      if (out.state == FLIGHT_DEPLOYED) {
        beeper_play_height(&beeper, out.apogee_m, in.now_ms);
      }
    }

    if (last_tick_ms - last_print_ms >= PRINT_MS) {
      last_print_ms = last_tick_ms;
      HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
      if (out.state != FLIGHT_ASCENT) {     /* printing takes most of a tick */
        sensors_print(&in);
      }
    }

    run_bench_command(out.state == FLIGHT_IDLE, &beeper, in.now_ms);
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSIDiv = RCC_HSI_DIV1;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV1;
  RCC_OscInitStruct.PLL.PLLN = 8;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

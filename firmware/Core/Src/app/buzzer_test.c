#include "app/buzzer_test.h"

#include "app/serial.h"
#include "main.h"

#define BEEP_MS 500u

void buzzer_test(void)
{
    serial_print("buzzer_test=start\r\n");

    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_SET);
    HAL_Delay(BEEP_MS);
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);

    serial_print("buzzer_test=done\r\n");
}

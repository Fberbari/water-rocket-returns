#include "app/serial.h"

#include <string.h>

#include "usart.h"

#define SERIAL_TIMEOUT_MS 100u

void serial_print(const char *text)
{
    HAL_UART_Transmit(&huart2, (const uint8_t *)text, (uint16_t)strlen(text), SERIAL_TIMEOUT_MS);
}

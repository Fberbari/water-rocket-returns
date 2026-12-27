#include "app/battery.h"

#include "adc.h"

#define ADC_REF_MV     3300u    /* the board's 3.3 V supply */
#define ADC_MAX        4095u    /* 12-bit */
#define DIVIDER_RATIO  3u       /* 10k / 5k */
#define ADC_TIMEOUT_MS 5u

void battery_init(void)
{
    HAL_ADCEx_Calibration_Start(&hadc1);
}

uint32_t battery_read_mv(void)
{
    uint32_t mv = 0;

    HAL_ADC_Start(&hadc1);
    if (HAL_ADC_PollForConversion(&hadc1, ADC_TIMEOUT_MS) == HAL_OK) {
        mv = HAL_ADC_GetValue(&hadc1) * ADC_REF_MV * DIVIDER_RATIO / ADC_MAX;
    }
    HAL_ADC_Stop(&hadc1);

    return mv;
}

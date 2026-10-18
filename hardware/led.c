#include "led.h"

/* ---------- 内部：按接法把"逻辑状态"翻译成"实际电平" ---------- */
#if LED_ACTIVE_LOW
  #define LED_LEVEL_ON    GPIO_PIN_RESET
  #define LED_LEVEL_OFF   GPIO_PIN_SET
#else
  #define LED_LEVEL_ON    GPIO_PIN_SET
  #define LED_LEVEL_OFF   GPIO_PIN_RESET
#endif


void LED_Init(void)
{
    GPIO_InitTypeDef gpio = {0};

    /* 根据 LED_PORT 使能对应时钟 */
    if      (LED_PORT == GPIOA) { __HAL_RCC_GPIOA_CLK_ENABLE(); }
    else if (LED_PORT == GPIOB) { __HAL_RCC_GPIOB_CLK_ENABLE(); }
    else if (LED_PORT == GPIOC) { __HAL_RCC_GPIOC_CLK_ENABLE(); }
    else if (LED_PORT == GPIOD) { __HAL_RCC_GPIOD_CLK_ENABLE(); }

    gpio.Pin   = LED_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_PORT, &gpio);

    LED_Off();      /* 上电默认灭 */
}


void LED_On(void)
{
    HAL_GPIO_WritePin(LED_PORT, LED_PIN, LED_LEVEL_ON);
}


void LED_Off(void)
{
    HAL_GPIO_WritePin(LED_PORT, LED_PIN, LED_LEVEL_OFF);
}


void LED_Turn(void)
{
    HAL_GPIO_TogglePin(LED_PORT, LED_PIN);
}


void LED_Set(uint8_t on)
{
    HAL_GPIO_WritePin(LED_PORT, LED_PIN, on ? LED_LEVEL_ON : LED_LEVEL_OFF);
}


uint8_t LED_IsOn(void)
{
    return (HAL_GPIO_ReadPin(LED_PORT, LED_PIN) == LED_LEVEL_ON) ? 1 : 0;
}
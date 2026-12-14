#include "led.h"

/* 端口/引脚直接用 CubeMX 的宏，不重复定义 */
#define LED_PORT        LED_GPIO_Port
#define LED_PIN         LED_Pin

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
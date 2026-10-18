#ifndef __LED_H
#define __LED_H

#include "main.h"

/* ==================== 配置区：只改这里 ==================== */
#define LED_PORT          GPIOB          /* LED 所在端口 */
#define LED_PIN           GPIO_PIN_0     /* LED 所在引脚 */
#define LED_ACTIVE_LOW    1              /* 1=低电平点亮，0=高电平点亮 */
/* ========================================================== */

/**
 * @brief  初始化 LED 引脚（CubeMX 已配好时可不调用）
 */
void LED_Init(void);

/**
 * @brief  点亮 LED
 */
void LED_On(void);

/**
 * @brief  熄灭 LED
 */
void LED_Off(void);

/**
 * @brief  翻转 LED 状态
 */
void LED_Turn(void);

/**
 * @brief  设置 LED 状态
 * @param  on: 1 点亮，0 熄灭
 */
void LED_Set(uint8_t on);

/**
 * @brief  读取 LED 逻辑状态
 * @retval 1 亮，0 灭（已按 LED_ACTIVE_LOW 换算，不受接法影响）
 */
uint8_t LED_IsOn(void);

#endif /* __LED_H */
#ifndef __LED_H
#define __LED_H

#include "main.h"

/* ==================== 配置区：只改这里 ==================== */
/* 端口和引脚直接用 CubeMX 的 LED_GPIO_Port / LED_Pin，不重复定义 */
#define LED_ACTIVE_LOW    1     /* 1=低电平点亮，0=高电平点亮 */
/* ========================================================= */

#if LED_ACTIVE_LOW
  #define LED_LEVEL_ON    GPIO_PIN_RESET
  #define LED_LEVEL_OFF   GPIO_PIN_SET
#else
  #define LED_LEVEL_ON    GPIO_PIN_SET
  #define LED_LEVEL_OFF   GPIO_PIN_RESET
#endif

void LED_On(void);
void LED_Off(void);
void LED_Turn(void);
void LED_Set(uint8_t on);
uint8_t LED_IsOn(void);

#endif
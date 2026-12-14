//
// Created by wyt161 on 2026/10/19.
//
#ifndef __MYI2C_H
#define __MYI2C_H

#include "main.h"     /* HAL 工程里含 stm32f1xx_hal.h */
#include <stdint.h>

/* ============ 引脚配置：换引脚只改这 4 行 ============ */
#define MYI2C_SCL_PORT   GPIOB
#define MYI2C_SCL_PIN    GPIO_PIN_10
#define MYI2C_SDA_PORT   GPIOB
#define MYI2C_SDA_PIN    GPIO_PIN_11

void    MyI2C_Init(void);
void    MyI2C_Start(void);
void    MyI2C_Stop(void);
void    MyI2C_SendByte(uint8_t Byte);
uint8_t MyI2C_ReceiveByte(void);
void    MyI2C_SendAck(uint8_t AckBit);
uint8_t MyI2C_ReceiveAck(void);

#endif
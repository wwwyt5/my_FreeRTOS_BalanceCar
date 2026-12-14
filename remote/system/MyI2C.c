//
// Created by wyt161 on 2026/10/19.
//

#include "MyI2C.h"

/* 若逻辑分析仪看到时序异常导致通信失败，打开下面宏加小延时（72MHz 一般不需要） */
// #define MYI2C_DELAY()  do { for (volatile uint32_t _i = 0; _i < 20; _i++); } while (0)
#define MYI2C_DELAY()

/* ================== 引脚配置层 ================== */

static void MyI2C_W_SCL(uint8_t BitValue)
{
    HAL_GPIO_WritePin(MYI2C_SCL_PORT, MYI2C_SCL_PIN,
                      BitValue ? GPIO_PIN_SET : GPIO_PIN_RESET);
    MYI2C_DELAY();
}

static void MyI2C_W_SDA(uint8_t BitValue)
{
    HAL_GPIO_WritePin(MYI2C_SDA_PORT, MYI2C_SDA_PIN,
                      BitValue ? GPIO_PIN_SET : GPIO_PIN_RESET);
    MYI2C_DELAY();
}

static uint8_t MyI2C_R_SDA(void)
{
    return (HAL_GPIO_ReadPin(MYI2C_SDA_PORT, MYI2C_SDA_PIN) == GPIO_PIN_SET) ? 1 : 0;
}

void MyI2C_Init(void)
{
    /* 引脚已由 CubeMX 的 MX_GPIO_Init() 配置为开漏输出、初始高电平；
       这里再释放一次总线，作为上电保险 */
    MyI2C_W_SDA(1);
    MyI2C_W_SCL(1);
}

/* ================== 协议层（原封不动） ================== */

void MyI2C_Start(void)
{
    MyI2C_W_SDA(1);
    MyI2C_W_SCL(1);
    MyI2C_W_SDA(0);
    MyI2C_W_SCL(0);
}

void MyI2C_Stop(void)
{
    MyI2C_W_SDA(0);
    MyI2C_W_SCL(1);
    MyI2C_W_SDA(1);
}

void MyI2C_SendByte(uint8_t Byte)
{
    uint8_t i;
    for (i = 0; i < 8; i++)
    {
        MyI2C_W_SDA(!!(Byte & (0x80 >> i)));
        MyI2C_W_SCL(1);
        MyI2C_W_SCL(0);
    }
}

uint8_t MyI2C_ReceiveByte(void)
{
    uint8_t i, Byte = 0x00;
    MyI2C_W_SDA(1);
    for (i = 0; i < 8; i++)
    {
        MyI2C_W_SCL(1);
        if (MyI2C_R_SDA()) { Byte |= (0x80 >> i); }
        MyI2C_W_SCL(0);
    }
    return Byte;
}

void MyI2C_SendAck(uint8_t AckBit)
{
    MyI2C_W_SDA(AckBit);
    MyI2C_W_SCL(1);
    MyI2C_W_SCL(0);
}

uint8_t MyI2C_ReceiveAck(void)
{
    uint8_t AckBit;
    MyI2C_W_SDA(1);
    MyI2C_W_SCL(1);
    AckBit = MyI2C_R_SDA();
    MyI2C_W_SCL(0);
    return AckBit;
}
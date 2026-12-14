#include "Serial.h"
#include "usart.h"      /* htim... 不对，是 huart1 */
#include <stdarg.h>
#include <stdio.h>
#include "BlueSerial.h"

/* ================= 全局接收缓冲 ================= */
volatile uint8_t Serial_RxData = 0;
volatile uint8_t Serial_RxFlag = 0;

/* ================= 初始化 ================= */
/**
 * @brief 串口初始化
 * @note  硬件配置（波特率、引脚、NVIC）全由 CubeMX 的 MX_USART1_UART_Init() 完成，
 *        这里只负责启动首次接收中断。
 */
void Serial_Init(void)
{
    HAL_UART_Receive_IT(&huart1, (uint8_t *)&Serial_RxData, 1);
}

/* ================= 发送 ================= */
void Serial_SendByte(uint8_t Byte)
{
    /* 超时 10ms：够发 1 字节（9600bps 下 1 字节约 1ms），超时说明总线卡死 */
    HAL_UART_Transmit(&huart1, &Byte, 1, 10);
}

void Serial_SendArray(uint8_t *Array, uint16_t Length)
{
    HAL_UART_Transmit(&huart1, Array, Length, Length * 2);
}

void Serial_SendString(char *String)
{
    uint16_t len = 0;
    while (String[len] != '\0') len++;
    HAL_UART_Transmit(&huart1, (uint8_t *)String, len, len * 2);
}

/* 保留教程的函数名和逻辑，内部用 SendByte 逐位发 */
uint32_t Serial_Pow(uint32_t X, uint32_t Y)
{
    uint32_t Result = 1;
    while (Y--) Result *= X;
    return Result;
}

void Serial_SendNumber(uint32_t Number, uint8_t Length)
{
    uint8_t i;
    for (i = 0; i < Length; i++)
    {
        Serial_SendByte(Number / Serial_Pow(10, Length - i - 1) % 10 + '0');
    }
}

/* ================= printf 重定向（GCC/CLion 关键） ================= */
/**
 * @note  在 CLion + GCC + newlib 下，printf 最终调用的是 _write，
 *        而不是 Keil 的 fputc。所以必须重写 _write。
 *        如果你以后换回 Keil 或 IAR，再换成 fputc 版本。
 */
int _write(int file, char *ptr, int len)
{
    (void)file;
    HAL_UART_Transmit(&huart1, (uint8_t *)ptr, len, len * 2);
    return len;
}

/* 变参 printf，效果和教程的的 Serial_Printf 一样 */
void Serial_Printf(char *format, ...)
{
    char String[100];
    va_list arg;
    va_start(arg, format);
    vsnprintf(String, sizeof(String), format, arg);
    va_end(arg);
    Serial_SendString(String);
}

/* ================= 接收 ================= */
uint8_t Serial_GetRxFlag(void)
{
    if (Serial_RxFlag == 1)
    {
        Serial_RxFlag = 0;
        return 1;
    }
    return 0;
}

uint8_t Serial_GetRxData(void)
{
    return Serial_RxData;
}

/* ================= 中断回调 ================= */
/**
 * @brief HAL 库接收完成回调
 * @note  HAL_UART_Receive_IT 每收到 1 字节触发一次，
 *        这里处理完数据后必须重新启动接收，否则只收一次就停了。
 */
// 在 Serial.c 中保留唯一的回调函数（删掉 BlueSerial.c 里的那个）
// void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
// {
//     // 如果是 USART1 收到数据
//     if (huart->Instance == USART1)
//     {
//         Serial_RxFlag = 1;
//         HAL_UART_Receive_IT(&huart1, (uint8_t *)&Serial_RxData, 1);
//     }
//     // 如果是 USART2 收到数据（蓝牙）
//     else if (huart->Instance == USART2)
//     {
//         // 2. 执行蓝牙接收逻辑
//         BlueSerial_RxCallback_Logic();
//     }
// }
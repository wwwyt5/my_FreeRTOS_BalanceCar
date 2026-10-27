#include "BlueSerial.h"
#include "usart.h"          /* huart2 */
#include <stdio.h>
#include <stdarg.h>

/* ================= 环形缓冲区 ================= */
static uint8_t  BlueSerial_Buffer[BLUE_SERIAL_BUFFER_SIZE];

/* ★ 必须 volatile：PutIndex 在中断里改，GetIndex 在主循环里改 */
static volatile uint16_t BlueSerial_PutIndex = 0;
static volatile uint16_t BlueSerial_GetIndex = 0;

uint8_t BlueSerial_RxData = 0; // <--- 新增这个

/* ================= 解析结果 ================= */
char BlueSerial_String[BLUE_SERIAL_STRING_SIZE];
char BlueSerial_StringArray[BLUE_SERIAL_FIELD_MAX][BLUE_SERIAL_FIELD_LEN];

/* ================= 初始化 ================= */
/**
 * @brief 蓝牙串口初始化
 * @note  硬件配置由 CubeMX 的 MX_USART2_UART_Init() 完成，
 *        这里只启动首次接收中断。
 */

void BlueSerial_Init(void)
{
    /* 接收缓冲：单字节丢到一个临时变量里，回调里再 Put 到环形缓冲 */
    HAL_UART_Receive_IT(&huart2, &BlueSerial_RxData, 1); // <--- 改这里
}
/* ================= 发送 ================= */

void BlueSerial_RxCallback_Logic(void)
{
    /* 1. 把收到的字节丢进环形缓冲区 */
    BlueSerial_Put(BlueSerial_RxData);

    /* 2. 重新启动接收，否则只能收一字节 */
    HAL_UART_Receive_IT(&huart2, &BlueSerial_RxData, 1);
}

void BlueSerial_SendByte(uint8_t Byte)
{
    HAL_UART_Transmit(&huart2, &Byte, 1, 10);
}

void BlueSerial_SendArray(uint8_t *Array, uint16_t Length)
{
    HAL_UART_Transmit(&huart2, Array, Length, Length * 2);
}

void BlueSerial_SendString(char *String)
{
    uint16_t len = 0;
    while (String[len] != '\0') len++;
    HAL_UART_Transmit(&huart2, (uint8_t *)String, len, len * 2);
}

void BlueSerial_Printf(char *format, ...)
{
    char String[BLUE_SERIAL_STRING_SIZE];
    va_list arg;
    va_start(arg, format);
    vsnprintf(String, sizeof(String), format, arg);   /* ★ 用 vsnprintf 防溢出 */
    va_end(arg);
    BlueSerial_SendString(String);
}

/* ================= 环形缓冲区（逻辑不变） ================= */
uint8_t BlueSerial_Put(uint8_t Byte)
{
    if ((BlueSerial_PutIndex + 1) % BLUE_SERIAL_BUFFER_SIZE == BlueSerial_GetIndex)
    {
        return 1;    /* 满 */
    }
    BlueSerial_Buffer[BlueSerial_PutIndex] = Byte;
    if (BlueSerial_PutIndex >= BLUE_SERIAL_BUFFER_SIZE - 1)
        BlueSerial_PutIndex = 0;
    else
        BlueSerial_PutIndex++;
    return 0;
}

uint8_t BlueSerial_Get(uint8_t *Byte)
{
    if (BlueSerial_GetIndex == BlueSerial_PutIndex)
    {
        *Byte = 0;
        return 1;    /* 空 */
    }
    *Byte = BlueSerial_Buffer[BlueSerial_GetIndex];
    if (BlueSerial_GetIndex >= BLUE_SERIAL_BUFFER_SIZE - 1)
        BlueSerial_GetIndex = 0;
    else
        BlueSerial_GetIndex++;
    return 0;
}

uint16_t BlueSerial_Length(void)
{
    return (BlueSerial_PutIndex + BLUE_SERIAL_BUFFER_SIZE - BlueSerial_GetIndex)
           % BLUE_SERIAL_BUFFER_SIZE;
}

uint8_t BlueSerial_Read(uint16_t Index)
{
    return BlueSerial_Buffer[(BlueSerial_GetIndex + Index) % BLUE_SERIAL_BUFFER_SIZE];
}

void BlueSerial_ClearBuffer(void)
{
    for (uint16_t i = 0; i < BLUE_SERIAL_BUFFER_SIZE; i++)
        BlueSerial_Buffer[i] = 0;
    BlueSerial_PutIndex = 0;
    BlueSerial_GetIndex = 0;
}

/* ================= 帧检测 / 解析（逻辑不变，加越界保护） ================= */
uint8_t BlueSerial_ReceiveFlag(void)
{
    uint8_t  Flag   = 0;
    uint16_t Length = BlueSerial_Length();
    for (uint16_t i = 0; i < Length; i++)
    {
        if (BlueSerial_Read(i) == '[')
            Flag = 1;
        else if (BlueSerial_Read(i) == ']' && Flag == 1)
            return 1;
    }
    return 0;
}

void BlueSerial_Receive(void)
{
    uint16_t p = 0, k = 0;
    uint8_t  Flag = 0;
    uint16_t Length = BlueSerial_Length();

    /* 第一步：从环形缓冲里取出 [....] 中的内容，存到 BlueSerial_String */
    for (uint16_t i = 0; i < Length; i++)
    {
        uint8_t Byte;
        BlueSerial_Get(&Byte);
        if (Byte == '[')
        {
            Flag = 1;
            p = 0;
        }
        else if (Byte == ']' && Flag == 1)
        {
            BlueSerial_String[p] = '\0';
            break;
        }
        else if (Flag == 1)
        {
            if (p < BLUE_SERIAL_STRING_SIZE - 1)
                BlueSerial_String[p++] = Byte;
        }
    }

    /* 第二步：按逗号拆分到 StringArray[p][k] */
    p = 0;
    k = 0;
    for (uint16_t i = 0; BlueSerial_String[i] != '\0'; i++)
    {
        if (BlueSerial_String[i] == ',')
        {
            BlueSerial_StringArray[p][k] = '\0';
            p++;
            k = 0;
            if (p >= BLUE_SERIAL_FIELD_MAX) return;   /* ★ 字段数超限，停止解析 */
        }
        else
        {
            if (k < BLUE_SERIAL_FIELD_LEN - 1)
                BlueSerial_StringArray[p][k++] = BlueSerial_String[i];
        }
    }
    BlueSerial_StringArray[p][k] = '\0';
}


#ifndef __BLUE_SERIAL_H
#define __BLUE_SERIAL_H

#include "main.h"
#include <string.h>
#include <stdlib.h>
#include <stdint.h>

#define BLUE_SERIAL_BUFFER_SIZE     100U
#define BLUE_SERIAL_STRING_SIZE     100U
#define BLUE_SERIAL_FIELD_MAX       6U      /* 指令最多几个字段 */
#define BLUE_SERIAL_FIELD_LEN       20U     /* 每个字段最长字节数 */

/* ================= 新增声明 ================= */
extern uint8_t BlueSerial_RxData;   // 接收单字节的变量
void BlueSerial_RxCallback_Logic(void); // 中断逻辑处理函数

/* 解析结果：一帧 "[f1,f2,f3]" 会拆到 StringArray[0..N] 里 */
extern char BlueSerial_String[BLUE_SERIAL_STRING_SIZE];
extern char BlueSerial_StringArray[BLUE_SERIAL_FIELD_MAX][BLUE_SERIAL_FIELD_LEN];

void     BlueSerial_Init(void);
void     BlueSerial_SendByte(uint8_t Byte);
void     BlueSerial_SendArray(uint8_t *Array, uint16_t Length);
void     BlueSerial_SendString(char *String);
void     BlueSerial_Printf(char *format, ...);

uint8_t  BlueSerial_Put(uint8_t Byte);
uint8_t  BlueSerial_Get(uint8_t *Byte);
uint16_t BlueSerial_Length(void);
uint8_t  BlueSerial_Read(uint16_t Index);
void     BlueSerial_ClearBuffer(void);

uint8_t  BlueSerial_ReceiveFlag(void);
void     BlueSerial_Receive(void);

#endif
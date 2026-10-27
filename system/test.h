#ifndef __TEST_H
#define __TEST_H

#include "main.h"
#include <stdint.h>

/* ============ 独立测试函数，想测哪个直接调哪个 ============ */
void Test_Serial(void);        /* 串口收发测试，调用一次刷新一帧 */

/* 测试模式枚举：可自由扩展 */
typedef enum {
    TEST_MODE_MOTOR = 0,      /* 电机点动 + 状态显示 */
    TEST_MODE_ENCODER,        /* 编码器测速 + 点动 */
    TEST_MODE_MPU,            /* MPU6050 六轴数据 */
    TEST_MODE_SYSTEM,         /* 系统信息（tick、转速） */
    TEST_MODE_COUNT
} TestMode;

void        Test_Init(void);          /* 初始化，上电调一次 */
void        Test_Loop(void);          /* 主循环每次调用，内部完成逻辑+显示 */
void        Test_SetMode(TestMode m); /* 手动设置模式 */
TestMode    Test_GetMode(void);
const char* Test_GetModeName(TestMode m);
void Test_BlueSerial(void);
void Test_NRF24L01_WithKey(void);
void Receive_Joystick(void);


#endif
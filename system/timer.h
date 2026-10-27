//
// Created by wyt161 on 2026/10/18.
//

#ifndef __TIMER_H
#define __TIMER_H

#include "main.h"

/* ==================== 时基接口 ==================== */
void     Timer_Init(void);
uint32_t Timer_GetTick(void);      /* 获取系统运行毫秒数，约 49.7 天回绕 */

/* ==================== 全局状态标志 ==================== */
extern volatile uint8_t DebugFlag; /* 1=调试模式，冻结周期性控制任务 */
extern volatile uint8_t RunFlag;   /* 1=平衡控制运行中 */

/* ==================== 速度反馈 (RPS 单位) ==================== */
extern float AveSpeed, DifSpeed;   /* 平均速度 / 差速，50ms 更新一次 */

/* ==================== PWM 控制量 ==================== */
extern int16_t LeftPWM, RightPWM;  /* 左右轮最终 PWM */
extern int16_t AvePWM,  DifPWM;    /* 平均 PWM / 差分 PWM */
extern volatile uint16_t Serial_Timeout;
/* ==================== 中断监控 ==================== */
extern uint8_t  TimerErrorFlag;
extern uint16_t TimerCount;

extern int16_t AX, AY, AZ, GX, GY, GZ;
extern volatile float AngleAcc;
extern volatile float AngleGyro;
extern volatile float Angle;

#endif
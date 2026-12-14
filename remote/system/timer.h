//
// Created by wyt161 on 2026/10/18.
//

#ifndef __TIMER_H
#define __TIMER_H

#include "main.h"

/* 时基：TIM1 1ms 更新中断 */
void Timer_Init(void);
uint32_t Timer_GetTick(void);      /* 系统运行毫秒数，约 49.7 天回绕 */

/* 全局状态（建议后续统一挪到 app/state.c，这里先集中定义） */
extern volatile uint8_t DebugFlag; /* 1=调试模式，冻结周期性控制任务 */
extern volatile uint8_t RunFlag;   /* 1=平衡控制运行中 */

#endif
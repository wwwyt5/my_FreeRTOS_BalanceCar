#ifndef __ENCODER_H
#define __ENCODER_H

#include "main.h"
#include <stdint.h>

/* ===== 编码器标定值（实测：车轮输出轴转一圈的计数） ===== */
#define COUNTS_PER_REV_L    409   /* 左轮 10 圈 4091 */
#define COUNTS_PER_REV_R    409   /* 右轮 10 圈 4086 */

/* 速度快照：中断里更新，主循环里读。加 volatile 防止被优化 */
extern volatile int16_t  encL_pulse;    /* 50ms 内左轮脉冲增量 */
extern volatile int16_t  encR_pulse;    /* 50ms 内右轮脉冲增量 */
extern volatile int16_t  speedL_rpm;    /* 左轮转速，单位 RPM */
extern volatile int16_t  speedR_rpm;    /* 右轮转速 */

void    Encoder_Init(void);
int16_t Encoder_Get(uint8_t n);   /* n=1 左轮(TIM3), n=2 右轮(TIM4) */

/**
 * @brief 编码器采样 + 换算速度
 * @note  必须在 1ms 定时中断的 50ms 分频分支里调用
 */
void Encoder_UpdateSpeed(void);


#endif
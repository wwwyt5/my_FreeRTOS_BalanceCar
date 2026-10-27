#ifndef __ATTITUDE_H
#define __ATTITUDE_H
#include "main.h"

#define ATTITUDE_PERIOD_MS   10U      /* 用 timer.c 的 cnt10 分频保持一致 */
#define ATTITUDE_DT          0.01f    /* = PERIOD_MS / 1000 */
#define ATTITUDE_ALPHA0      0.8f     /* 加速度角一阶低通 */
#define ATTITUDE_ALPHA1_MIN  0.005f   /* 互补最小修正系数 */
#define ATTITUDE_ALPHA1_MAX  0.02f    /* 互补最大修正系数 */
#define ATTITUDE_FALL_DEG    50.0f

extern volatile float AngleAcc;          /* 原始加速度角 */
extern volatile float AngleAcc_Cali;     /* 中心校准后 */
extern volatile float AngleAcc_Filter;   /* 低通后 */
extern volatile float AngleDelta;        /* 本周期陀螺增量 */
extern volatile float AngleGyro;         /* 融合前的陀螺预测值（调试用） */
extern volatile float Angle;             /* 最终俯仰角 */
extern float gyro_offset;                /* 陀螺零偏（你原来的） */
extern float AngleAcc_Offset;            /* 中心角偏差（新增） */

void Attitude_Init(void);
void Attitude_Update(void);              /* 只能由 timer.c 的 10ms 分支调用 */
void Attitude_Reset(void);               /* RunFlag 0→1 时调，Angle = 当前加速度角 */
#endif
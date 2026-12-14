//
// Created by wyt161 on 2026/10/18.
//

#ifndef __TIMER_H
#define __TIMER_H

#include "main.h"

/* ==================== 时基接口 ==================== */
uint32_t Timer_GetTick(void);      /* 获取系统运行毫秒数，约 49.7 天回绕
                                    * 注意：1ms 节拍由 HAL timebase(TIM1) 提供，
                                    * Timer_Init() 已废弃，不要再调用 */

/* ==================== 全局状态标志 ==================== */
extern volatile uint8_t DebugFlag; /* 1=调试模式，冻结周期性控制任务 */
extern volatile uint8_t RunFlag;   /* 1=平衡控制运行中（按键 K1 / VOFA+ 命令控制） */

/* ==================== 角度（单位 °） ==================== */
extern volatile float AngleRaw;    /* 互补滤波原始输出，未减机械零位 */
extern volatile float Angle;       /* = AngleRaw - g_ctrl.ZeroOffset，控制/显示用 */
extern volatile float YawRate;     /* 偏航角速度 °/s（陀螺 Z 轴，已减零偏），转向环反馈 */

/* ==================== 直立环可在线调参数 ====================
 * 写：VOFA+ 命令解析任务(task_comm) / 按键任务
 * 读：直立环任务(task_Control) 每 10ms 同步给 AnglePID
 * 每个成员都是 32 位对齐的 volatile float，单次读写天然原子，不需要加锁   */
typedef struct
{
    volatile float Kp;          /* 直立环 比例项 */
    volatile float Ki;          /* 直立环 积分项 */
    volatile float Kd;          /* 直立环 微分项 */
    volatile float Target;      /* 目标角度 °（直立 = 0） */
    volatile float ZeroOffset;  /* 机械零位 °：Angle = AngleRaw - ZeroOffset */
    volatile float DeadZone;    /* 最小输出补偿（PID_t.OutOffset），克服静摩擦 */

    /* ---------- 速度环（外环，50ms）：输出 = 目标角度 ---------- */
    volatile float SpdKp;       /* 速度环 比例 */
    volatile float SpdKi;       /* 速度环 积分 */
    volatile float SpdKd;       /* 速度环 微分 */
    volatile float SpdTarget;   /* 目标速度，单位 RPS（原地平衡 = 0） */
    volatile float SpdOutMax;   /* 速度环输出限幅（°）= 最大允许倾斜角 */
    volatile uint8_t SpdEnable; /* 1 = 速度环使能（接管 Target） */

    /* ---------- 编码器方向标定：手推车前进（正 PWM 方向）时应为正 ---------- */
    volatile float EncSignL;    /* 左轮符号 +1 / -1 */
    volatile float EncSignR;    /* 右轮符号 +1 / -1 */

    /* ---------- 转向环（默认关闭，命令 turn=1 打开） ----------
     * 反馈 = MPU6050 陀螺 Z 轴偏航角速度 YawRate(°/s)，输出 = 左右轮差速 PWM */
    volatile float TurnKp;      /* 转向环 比例 */
    volatile float TurnKi;      /* 转向环 积分 */
    volatile float TurnKd;      /* 转向环 微分 */
    volatile float TurnTarget;  /* 目标偏航角速度 °/s（0 = 保持直线/不转） */
    volatile float TurnOutMax;  /* 差速 PWM 限幅（±） */
    volatile float TurnSign;    /* 转向输出方向 +1 / -1（转反了就改 -1） */
    volatile uint8_t TurnEnable;/* 1 = 转向环使能（只能靠 turn=1 命令打开） */
    volatile float GzBias;      /* 陀螺 Z 轴零偏（原始 LSB），gyrozero 命令标定 */
} CtrlParam_t;

extern CtrlParam_t g_ctrl;

/* ==================== 速度反馈 (RPS 单位) ==================== */
extern volatile float AveSpeed, DifSpeed;   /* 平均速度 / 差速，50ms 更新一次（速度环任务写） */
extern volatile float LeftSpeed, RightSpeed;

/* ==================== PWM 控制量 ==================== */
extern int16_t LeftPWM, RightPWM;  /* 左右轮最终 PWM */
extern int16_t AvePWM,  DifPWM;    /* 平均 PWM / 差分 PWM */
extern volatile uint16_t Serial_Timeout;

/* ==================== 中断监控 ==================== */
extern uint8_t  TimerErrorFlag;
extern uint16_t TimerCount;

/* ==================== MPU6050 原始/中间量 ==================== */
extern int16_t AX, AY, AZ, GX, GY, GZ;
extern volatile float AngleAcc;
extern volatile float AngleGyro;

#endif

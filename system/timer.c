//
// Created by wyt161 on 2026/10/18.
//

#include "timer.h"
#include "tim.h"     /* htim1 */
#include "led.h"
// #include "key.h"
// #include "mpu6050.h"
// #include "pid.h"
// #include "motor.h"

/* 系统节拍计数器，每 1ms 加 1 */
static volatile uint32_t sys_tick = 0;

/* 全局标志位定义 */
volatile uint8_t DebugFlag = 0;
volatile uint8_t RunFlag = 0;

/**
 * @brief 初始化并启动 TIM1 1ms 中断
 */
void Timer_Init(void)
{
    if (HAL_TIM_Base_Start_IT(&htim1) != HAL_OK)   /* 1ms 更新中断 */
    {
        Error_Handler();
    }
}

/**
 * @brief 获取系统当前运行的毫秒数
 */
uint32_t Timer_GetTick(void)
{
    return sys_tick;
}

/**
 * @brief TIM 周期中断回调函数（覆盖 HAL 库的弱函数）
 * @note  所有定时器中断都会进这里，通过 Instance 判断
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    static uint16_t cnt10 = 0, cnt50 = 0, cnt500 = 0;

    if (htim->Instance != TIM1)
    {
        return;   /* 目前只有 TIM1 用周期中断；以后新增请在此分发 */
    }

    /* 非阻塞按键状态机：原版 Key_Tick 内部自带 20ms 分频，必须每 1ms 调一次 */
    // Key_Tick();

    /* 调试模式：冻结周期性控制任务（按键扫描保留在上面） */
    if (DebugFlag)
    {
        return;
    }

    sys_tick++;

    /* ---------- 10ms：采样 -> 解算 -> 角度环 ---------- */
    if (++cnt10 >= 10)
    {
        cnt10 = 0;

        /* 一直执行：读 MPU6050、互补滤波、倒地保护（|Angle|>50° 时 RunFlag=0） */
        // MPU_UpdateAngle();

        if (RunFlag)
        {
            // AnglePID_Calc();       /* 角度环 */
            // Motor_MixAndOutput();  /* 混控 + PWM 输出 */
        }
    }

    /* ---------- 50ms：测速 -> 速度环/转向环 ---------- */
    if (++cnt50 >= 50)
    {
        cnt50 = 0;

        /* 一直执行：读编码器，算平均速度/差速 */
        // Encoder_UpdateSpeed();

        if (RunFlag)
        {
            // SpeedPID_Calc();       /* 输出作为角度环目标 */
            // TurnPID_Calc();        /* 输出作为差速 PWM */
        }
    }

    /* ---------- 500ms：心跳，验证 1ms 节拍是否正常 ---------- */
    if (++cnt500 >= 500)
    {
        cnt500 = 0;
        LED_Turn();
    }
}

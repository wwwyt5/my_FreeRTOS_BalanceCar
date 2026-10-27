//
// Created by wyt161 on 2026/10/18.
//

#include "timer.h"
#include "tim.h"     /* htim1 */
#include "led.h"
#include "key.h"
#include "mpu6050.h"
#include "pid.h"
#include "tb6612.h"
#include <math.h>
#include "app.h"
#include "app2.h"
#include "Encoder.h"

/* ==================== 系统节拍 ==================== */
static volatile uint32_t sys_tick = 0;   /* 每 1ms 加 1，通过 Timer_GetTick() 获取 */

/* ==================== 状态标志 ==================== */
volatile uint8_t DebugFlag = 0;          /* 1=调试模式，冻结周期性控制任务 */
volatile uint8_t RunFlag   = 0;          /* 1=平衡控制运行中 */

/* ==================== 速度反馈 (单位: RPS) ==================== */
float AveSpeed = 0.0f, DifSpeed = 0.0f;  /* 平均速度 / 差速 */
float LeftSpeed= 0.0f, RightSpeed= 0.0f;

/* ==================== PWM 控制量 ==================== */
int16_t LeftPWM = 0, RightPWM = 0;       /* 左右轮最终 PWM 输出 */
int16_t AvePWM  = 0, DifPWM   = 0;       /* 中间变量：平均PWM / 差分PWM */

/* ==================== 中断运行状态监控 ==================== */
uint8_t  TimerErrorFlag = 0;             /* 1=中断函数执行超时(超过1ms) */
uint16_t TimerCount     = 0;             /* 中断执行完毕时的计数器值 */
volatile uint16_t Serial_Timeout = 0;
int16_t AX, AY, AZ, GX, GY, GZ;
volatile float AngleAcc  = 0;
volatile float AngleGyro = 0;
volatile float Angle     = 0;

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
        return;
    }

    /* ================== 1. 基础任务 (每1ms必做) ================== */
    Key_Tick();          // 按键状态机扫描
    sys_tick++;          // 系统时基增加

    if (DebugFlag)
    {
        return;
    }

    /* ================== 2. 10ms 控制任务 ================== */
    if (++cnt10 >= 10)
    {
        cnt10 = 0;

        MPU6050_GetData(&AX, &AY, &AZ, &GX, &GY, &GZ);

        // AngleAcc = -atan2(AX, AZ) / 3.14159 * 180;
        //
        // AngleGyro = Angle + GY / 32768.0 * 2000 * 0.001;
        //
        // float Alpha = 0.02;
        // Angle = Alpha * AngleAcc + (1 - Alpha) * AngleGyro;

        AngleAcc = -atan2(AX, AZ) / 3.14159f * 180.0f;
        AngleAcc -= 1.3;
        AngleGyro = (GY / 32768.0f) * 2000.0f;

        float dt = 0.01f;
        float Alpha = 0.02f;

        Angle = Alpha * AngleAcc + (1.0f - Alpha) * (Angle + AngleGyro * dt);

        if (Angle > 50 || Angle < -50)
        {
            RunFlag = 0;
        }

        if (RunFlag)
        {
            AnglePID.Actual = Angle;
            PID_Update(&AnglePID);
            AvePWM = -AnglePID.Out;

            LeftPWM = AvePWM + DifPWM / 2;
            RightPWM = AvePWM - DifPWM / 2;

            if (LeftPWM > 100) {LeftPWM = 100;} else if (LeftPWM < -100) {LeftPWM = - 100;}
            if (RightPWM > 100) {RightPWM = 100;} else if (RightPWM < -100) {RightPWM = - 100;}

            TB6612_SetSpeedLR(LeftPWM, RightPWM);
        }
        else
        {
            TB6612_SetSpeedLR(0, 0);
        }
        // 在这里写：MPU6050读取、姿态解算(Attitude_Update)、角度环PID

    }

    /* ================== 3. 50ms 控制任务 ================== */
    if (++cnt50 >= 50)
    {
        cnt50 = 0;
        LeftSpeed = Encoder_Get(1) / 44.0 / 0.05 / 9.27666;
        RightSpeed = Encoder_Get(1) / 44.0 / 0.05 / 9.27666;

        AveSpeed = (LeftSpeed + RightSpeed) / 2.0;
        DifSpeed = LeftSpeed - RightSpeed;

        if (RunFlag)
        {
            SpeedPID.Actual = AveSpeed;
            PID_Update(&SpeedPID);
            AnglePID.Target = SpeedPID.Out;

            TurnPID.Actual = DifSpeed;
            PID_Update(&TurnPID);
            DifPWM = TurnPID.Out;
        }

        // ...
    }

    /* ================== 4. 500ms 心跳任务 ================== */
    if (++cnt500 >= 500)
    {
        cnt500 = 0;
        if (RunFlag)
        {
            LED_Turn();
        }
        else
        {
            LED_Off();
        }
    }

    /* ================== 5. 超时检测 (必须放最后) ================== */
    if (__HAL_TIM_GET_FLAG(htim, TIM_FLAG_UPDATE) != RESET)
    {
        TimerErrorFlag = 1;  // 说明刚才执行超过1ms了
        __HAL_TIM_CLEAR_FLAG(htim, TIM_FLAG_UPDATE); // 清除标志，防止无限连发
    }

    TimerCount = __HAL_TIM_GET_COUNTER(htim);
}

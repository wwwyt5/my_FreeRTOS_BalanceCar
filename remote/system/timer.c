/**
* @file   timer.c
 * @brief  1ms 系统节拍 + 周期任务调度（阶段 1：仅按键 + 时基）
 */

#include "timer.h"
#include "tim.h"
#include "key.h"
#include "teset.h"
#include "app.h"


static volatile uint32_t sys_tick = 0;
volatile uint8_t DebugFlag = 0;
volatile uint8_t RunFlag   = 0;

int16_t LeftPWM, RightPWM;
int16_t AvePWM, DifPWM;

void Timer_Init(void)
{
    if (HAL_TIM_Base_Start_IT(&htim1) != HAL_OK)
    {
        Error_Handler();
    }
}

uint32_t Timer_GetTick(void)
{
    return sys_tick;
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    // 这三个静态变量计数器保留，增加一个 cnt100
    static uint16_t cnt10 = 0, cnt50 = 0, cnt100 = 0, cnt500 = 0;

    /* 【关键】FreeRTOS 下 SysTick 被内核占用，HAL 时基改成了 TIM4
       (见 stm32f1xx_hal_timebase_tim.c)。TIM4 的更新中断最终也会走到这个
       HAL_TIM_PeriodElapsedCallback，必须在这里调用 HAL_IncTick()，
       否则 uwTick 永远为 0，HAL_GetTick()/HAL_Delay() 全部失效
       (main.c 里 OLED_Init 之前的 HAL_Delay(20) 会死等，屏幕自然全黑)。 */
    if (htim->Instance == TIM4) {
        HAL_IncTick();
        return;
    }

    if (htim->Instance != TIM1) {
        return;
    }

    /* 按键扫描：必须每 1ms 调一次（全局只在这里调） */
    Key_Tick();

    /* 调试模式：冻结周期性控制，但按键保留 */

    sys_tick++;

    /* ---------- 10ms 槽 ---------- */
    if (++cnt10 >= 10)
    {
        cnt10 = 0;
        // ...
    }

    /* ---------- 50ms 槽 ---------- */
    if (++cnt50 >= 50)
    {
        cnt50 = 0;
        // ...
    }

    /* ---------- 100ms 槽：遥控器发送 NRF 标志位 ---------- */
    if (++cnt100 >= 100)
    {
        cnt100 = 0;

    }

    /* ---------- 500ms 槽 ---------- */
    if (++cnt500 >= 500)
    {
        cnt500 = 0;
        // ...
    }
}

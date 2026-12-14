#include "task_main.h"
#include "key.h"
#include "led.h"

/* ============================================================================
 * 按键任务
 * ----------------------------------------------------------------------------
 *  K1（PB1，低电平按下）单击：开启 / 关闭直立环
 *  另兼 LED 心跳灯：500ms 翻转一次 —— 只要灯在闪，说明 FreeRTOS 还在跑
 *
 * ★ 按键状态机 Key_Tick() 必须每 1ms 调用一次，已放进 main.c 的
 *   HAL_TIM_PeriodElapsedCallback(TIM1) 里（TIM1 同时是 HAL 的 1ms 时基）。
 * ==========================================================================*/

void StartKeyTask(void *argument)
{
    uint32_t ledTick;

    (void)argument;

    ledTick = osKernelGetTickCount();

    for (;;)
    {
        /* 1) K1 单击：切换直立环启停 */
        if (Key_Check(KEY_1, KEY_SINGLE) != 0U)
        {
            if (RunFlag != 0U)
            {
                App_RequestRun(0U);
            }
            else
            {
                App_RequestRun(1U);
            }
        }

        /* 2) 心跳灯：PC13 低电平点亮（LED_ACTIVE_LOW = 1） */
        if ((osKernelGetTickCount() - ledTick) >= 500U)
        {
            ledTick = osKernelGetTickCount();
            LED_Turn();
        }

        (void)osDelay(10U);
    }
}

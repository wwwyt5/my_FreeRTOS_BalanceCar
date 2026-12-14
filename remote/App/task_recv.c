
#include "cmsis_os2.h"
#include "main.h"
#include "FreeRTOS.h"
#include "NRF24L01.h"
#include "semphr.h"
#include "task_main.h"
#include "task.h"

float display_kp = 0.0f, display_ki = 0.0f, display_kd = 0.0f;

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == IRQ_Pin)
    {
        // 直接释放信号量，触发if (osSemaphoreAcquire(RecvSemHandle, portMAX_DELAY) == osOK)
        osSemaphoreRelease(RecvSemHandle);
    }
}

void StartRecvTask(void *argument)
{
    for (;;)
    {
        // 1. 死等信号量。如果没有中断唤醒，这个任务永远卡在这里，CPU 占用率为 0%。
        // portMAX_DELAY 表示无限期等待。
        if (osSemaphoreAcquire(RecvSemHandle, portMAX_DELAY) == osOK)
        {
            // 2. 被唤醒了！说明 IRQ 引脚被拉低，有数据来了。
            // 此时才去调用底层 SPI 读取。
            if (NRF24L01_Receive() == 1)
            {
                if (NRF24L01_RxPacket[0] == 0xAA) // 校验帧头
                {
                    // 3. 解析数据
                    int16_t kp_recv = (NRF24L01_RxPacket[1] << 8) | NRF24L01_RxPacket[2];
                    int16_t ki_recv = (NRF24L01_RxPacket[3] << 8) | NRF24L01_RxPacket[4];
                    int16_t kd_recv = (NRF24L01_RxPacket[5] << 8) | NRF24L01_RxPacket[6];

                    // 4. 将解析后的值赋给全局变量，供显示任务使用
                    display_kp = kp_recv / 100.0f;
                    display_ki = ki_recv / 100.0f;
                    display_kd = kd_recv / 100.0f;
                }
            }

            // 注意：有些 NRF 模块读完数据后，需要清除 IRQ 标志位（比如写 STATUS 寄存器）。
            // 这步通常包含在 NRF24L01_Receive() 函数内部了，如果没有，要记得在解析完后手动清除。
        }
    }
}
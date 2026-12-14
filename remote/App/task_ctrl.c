#include <stdint.h>
#include "AD.h"
#include "task_main.h"
#include "adc.h"
#include "NRF24L01.h"

uint8_t EditMode = 0;       // 0=驾驶, 1=调参
uint8_t CurrPID = 0;        // 0=Angle, 1=Speed, 2=Turn
uint8_t CurrParam = 0;      // 0=Kp, 1=Ki, 2=Kd
uint8_t IsLocked = 0;       // 0=未锁定(可切换), 1=锁定(可加减)
float StepSize = 0.01f;     // 默认步长

int8_t adjust = 0;          // 当前周期的调整值（累积）
uint8_t KEY = 0; // 在这里分配内存

void StartCtrlTask(void *argument)
{
    uint32_t key_msg;          // 用于接收队列消息
    uint8_t send_flag = 0;     // 发送成功标志

    for (;;)
    {
        // ================= 1. 查收按键事件 =================
        // 注意：超时时间填 0，表示“非阻塞”，如果没有按键，立刻往下执行
        if (osMessageQueueGet(QueueKeyHandle, &key_msg, NULL, 0) == osOK)
        {
            // 这里移植你原来的按键逻辑，只是把 Key_Check 换成了 switch-case
            switch (key_msg)
            {
            case 10: // KEY_10
                EditMode = !EditMode;
                KEY = 0;
                IsLocked = 0;
                break;
            case 9: // KEY_9
                if (EditMode == 0) KEY = 1;
                break;
            case 8: // KEY_8
                if (EditMode == 1) IsLocked = !IsLocked;
                break;
            case 3: // KEY_3
                if (EditMode == 1 && !IsLocked) CurrPID = (CurrPID + 2) % 3;
                break;
            case 4: // KEY_4
                if (EditMode == 1 && !IsLocked) CurrPID = (CurrPID + 1) % 3;
                break;
            case 1: // KEY_1
                if (EditMode == 1 && !IsLocked) CurrParam = (CurrParam + 2) % 3;
                break;
            case 2: // KEY_2
                if (EditMode == 1 && !IsLocked) CurrParam = (CurrParam + 1) % 3;
                break;
            case 7: // KEY_7
                if (EditMode == 1 && !IsLocked) {
                    StepSize = (StepSize == 0.01f) ? 0.1f : 0.01f;
                }
                break;
            case 5: // KEY_5 (增加)
                if (EditMode == 1 && IsLocked) adjust += 1;
                break;
            case 6: // KEY_6 (减少)
                if (EditMode == 1 && IsLocked) adjust -= 1;
                break;
            default:
                break;
            }
        }


        // ================= 3. 打包发送 =================
        // 原代码中的 joystickFlag 如果你还在用，可以保留。
        // 但在 RTOS 里，我们可以直接以 10ms 周期无条件发送（小车那边也会高频接收）。
        // 下面保留你的判断逻辑：
        NRF24L01_TxPacket[0] = 0x00;
        NRF24L01_TxPacket[1] = LV;
        NRF24L01_TxPacket[2] = RH;

        NRF24L01_TxPacket[3] = 0;
        NRF24L01_TxPacket[4] = 0;
        NRF24L01_TxPacket[5] = KEY;

        NRF24L01_TxPacket[6] = EditMode;
        NRF24L01_TxPacket[7] = (CurrPID << 4) | CurrParam;
        NRF24L01_TxPacket[8] = adjust;
        NRF24L01_TxPacket[9] = (StepSize == 0.1f) ? 1 : 0;

        send_flag = NRF24L01_Send();

        adjust = 0;
        if (send_flag == 1) {
            KEY = 0; // 发送成功清除按键标志
        }

        // ================= 4. 固定周期延时 =================
        osDelay(10);
    }
}

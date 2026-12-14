#include "key.h"
#include "task_main.h"
// 如果你有专门的按键驱动头文件，请在这里包含，比如 #include "key.h"

void StartKeyTask(void *argument)
{
    uint32_t key_msg; // 准备用来装键值，必须和 QueueKey 的 Item Size 一致

    for (;;)
    {
        // ================= KEY_10 (切换模式) =================
        // 只要按了单次，就往队列里扔个 10
        if (Key_Check(KEY_10, KEY_SINGLE))
        {
            key_msg = 10;
            // 参数1: 队列句柄；参数2: 数据地址；参数3: 优先级(不用)；参数4: 超时时间(0代表满了就不等了)
            osMessageQueuePut(QueueKeyHandle, &key_msg, 0, 0);
        }

        // ================= KEY_9 (驾驶模式下的特殊按键) =================
        if (Key_Check(KEY_9, KEY_SINGLE))
        {
            key_msg = 9;
            osMessageQueuePut(QueueKeyHandle, &key_msg, 0, 0);
        }

        // ================= KEY_8 (锁定/解锁) =================
        if (Key_Check(KEY_8, KEY_SINGLE))
        {
            key_msg = 8;
            osMessageQueuePut(QueueKeyHandle, &key_msg, 0, 0);
        }

        // ================= KEY_3 和 KEY_4 (切换 PID 环) =================
        if (Key_Check(KEY_3, KEY_SINGLE))
        {
            key_msg = 3;
            osMessageQueuePut(QueueKeyHandle, &key_msg, 0, 0);
        }
        if (Key_Check(KEY_4, KEY_SINGLE))
        {
            key_msg = 4;
            osMessageQueuePut(QueueKeyHandle, &key_msg, 0, 0);
        }

        // ================= KEY_1 和 KEY_2 (切换参数) =================
        if (Key_Check(KEY_1, KEY_SINGLE))
        {
            key_msg = 1;
            osMessageQueuePut(QueueKeyHandle, &key_msg, 0, 0);
        }
        if (Key_Check(KEY_2, KEY_SINGLE))
        {
            key_msg = 2;
            osMessageQueuePut(QueueKeyHandle, &key_msg, 0, 0);
        }

        // ================= KEY_7 (切换步长) =================
        if (Key_Check(KEY_7, KEY_SINGLE))
        {
            key_msg = 7;
            osMessageQueuePut(QueueKeyHandle, &key_msg, 0, 0);
        }

        // ================= KEY_5 和 KEY_6 (增加/减少，支持长按) =================
        // 【重点】这里用了 SINGLE | REPEAT，意味着长按会连续触发
        if (Key_Check(KEY_5, KEY_SINGLE | KEY_REPEAT))
        {
            key_msg = 5;
            osMessageQueuePut(QueueKeyHandle, &key_msg, 0, 0);
        }
        if (Key_Check(KEY_6, KEY_SINGLE | KEY_REPEAT))
        {
            key_msg = 6;
            osMessageQueuePut(QueueKeyHandle, &key_msg, 0, 0);
        }

        // ================= 延时 =================
        // 按键扫描周期通常为 10ms 到 20ms，这里用 10ms。
        // 这期间 CPU 会去执行发送、显示或接收任务。
        osDelay(10);
    }
}
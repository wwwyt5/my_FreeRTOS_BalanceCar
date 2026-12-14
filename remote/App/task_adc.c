#include "AD.h"
#include "task_main.h"
#include "adc.h"
#include "task.h"

// ================= 全局变量定义 =================
int16_t AD_LH, AD_LV, AD_RH, AD_RV;
int8_t LH = 0, LV = 0, RH = 0, RV = 0;

void StartADCTask(void *argument)
{
    // 变量定义在循环外，减少堆栈开销
    int16_t temp_LH, temp_LV, temp_RH, temp_RV;

    for (;;)
    {
        // 1. 读取原始 ADC 值 (0~4095)
        AD_LH = AD_GetValue(ADC_CHANNEL_0);
        AD_LV = AD_GetValue(ADC_CHANNEL_1);
        AD_RH = AD_GetValue(ADC_CHANNEL_2);
        AD_RV = AD_GetValue(ADC_CHANNEL_3);

        // 2. 归一化到 -101 ~ +101 的范围
        temp_LH = (AD_LH - 2048) / 2049.0 * 101;
        temp_LV = (AD_LV - 2048) / 2049.0 * 101;
        temp_RH = (AD_RH - 2048) / 2049.0 * 101;
        temp_RV = (AD_RV - 2048) / 2049.0 * 101;

        // 3. 死区处理（防止摇杆回中不准产生微小漂移）
        if (temp_LH >= -3 && temp_LH <= 3) temp_LH = 0;
        if (temp_LV >= -3 && temp_LV <= 3) temp_LV = 0;
        if (temp_RH >= -3 && temp_RH <= 3) temp_RH = 0;
        if (temp_RV >= -3 && temp_RV <= 3) temp_RV = 0;

        // 4. 原子性更新到全局变量（保护多任务读取）
        // 虽然 16 位读取是原子的，但为了养成好习惯，这里加个极短的临界区
        taskENTER_CRITICAL();           //防止抢断
        LH = temp_LH;
        LV = temp_LV;
        RH = temp_RH;
        RV = temp_RV;
        taskEXIT_CRITICAL();            //防止抢断

        // 5. 采集周期延时
        // 摇杆数据不需要刷新太快，20ms (50Hz) 足够了。
        // 这里的延时会让出 CPU，让其他任务运行。
        osDelay(20);
    }
}
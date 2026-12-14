#include "Encoder.h"
#include "tim.h"      /* 需要 htim3 / htim4 */

/* 速度快照定义 */
volatile int16_t encL_pulse = 0;
volatile int16_t encR_pulse = 0;
volatile int16_t speedL_rpm = 0;
volatile int16_t speedR_rpm = 0;/* 速度快照定义 */


/**
 * @brief 编码器初始化
 * @note  TIM3/TIM4 的时基、编码器模式、输入滤波、引脚复用
 *        全部由 CubeMX 的 MX_TIM3_Init() / MX_TIM4_Init() 完成。
 *        这里只负责：启动编码器 + 处理 TIM4 的极性反相。
 */
void Encoder_Init(void)
{
    /* 启动编码器接口（两个通道都启用） */
    HAL_TIM_Encoder_Start(&htim3, TIM_CHANNEL_ALL);
    HAL_TIM_Encoder_Start(&htim4, TIM_CHANNEL_ALL);

    /*
     * 教程里 TIM4 用的是 Rising / Falling 极性（右轮镜像安装）。
     * 如果 CubeMX 里已经配了 CH2 = Falling，这两行可以删；
     * 如果 CubeMX 里两个通道都配的 Rising，靠这两行把 CH2 反相。
     * 重复置位不会出错（|= 幂等），所以留着最保险。
     */
    htim4.Instance->CCER |= TIM_CCER_CC2P;

    /* 清零计数器，保证从 0 开始 */
    __HAL_TIM_SET_COUNTER(&htim3, 0);
    __HAL_TIM_SET_COUNTER(&htim4, 0);
}

/**
 * @brief 读取编码器计数值并清零
 * @param n 1=左轮(TIM3)  2=右轮(TIM4)
 * @return 上次读取到现在的脉冲增量，正数=正转，负数=反转
 * @note  返回值是 int16_t：计数寄存器是 16 位无符号，
 *        强转为 int16_t 后 65535→-1, 65534→-2，天然带符号。
 *        前提是两次读取之间增量不超过 ±32767（不会溢出）。
 */
int16_t Encoder_Get(uint8_t n)
{
    int16_t Temp;

    if (n == 1)
    {
        Temp = (int16_t)__HAL_TIM_GET_COUNTER(&htim3);
        __HAL_TIM_SET_COUNTER(&htim3, 0);
        return Temp;
    }
    else if (n == 2)
    {
        Temp = (int16_t)__HAL_TIM_GET_COUNTER(&htim4);
        __HAL_TIM_SET_COUNTER(&htim4, 0);
        return Temp;
    }
    return 0;
}

/**
 * @brief 编码器采样 + 换算速度
 * @note  采样周期 50ms。整数运算，无浮点。
 *        RPM = 脉冲数 × 1200 / 每圈计数
 *        其中 1200 = 60 / 0.05（60 秒 / 50ms）
 */
void Encoder_UpdateSpeed(void)
{
    int16_t dl = Encoder_Get(1);
    int16_t dr = Encoder_Get(2);

    encL_pulse = dl;
    encR_pulse = dr;

    /* 整数 RPM 计算，用 int32 做中间值防止溢出 */
    speedL_rpm = (int16_t)(((int32_t)dl * 1200) / COUNTS_PER_REV_L);
    speedR_rpm = (int16_t)(((int32_t)dr * 1200) / COUNTS_PER_REV_R);
}

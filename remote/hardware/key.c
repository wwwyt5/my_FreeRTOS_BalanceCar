#include "key.h"

/* =====================================================================
 * 时间参数配置区（单位：毫秒 ms）
 * 注意：Key_Tick 必须放在 1ms 的定时器中断里，每 1ms 调用一次！
 * ===================================================================== */
#define KEY_SCAN_MS         20U     /* 扫描周期：每 20ms 去读一次引脚，顺便当软件消抖用 */
#define KEY_LONG_MS         1000U   /* 长按判定：按住超过 1000ms（1秒），算长按 */
#define KEY_REPEAT_MS       100U    /* 连发间隔：长按之后，每隔 100ms 触发一次“连发”事件 */
#define KEY_DOUBLE_MS       0U      /* 双击窗口：设为 0 表示关闭双击检测（防止单击响应变慢）*/

/* =====================================================================
 * 硬件引脚映射
 * ===================================================================== */
typedef struct
{
    GPIO_TypeDef *port;
    uint16_t      pin;
} Key_Pin_t;

/* 将外部定义的引脚宏（如 KEY1_PORT）映射到按键序号（0~KEY_COUNT-1） */
static const Key_Pin_t Key_Pin[KEY_COUNT] =
{
    {KEY1_PORT,  KEY1_PIN},
    {KEY2_PORT,  KEY2_PIN},
    {KEY3_PORT,  KEY3_PIN},
    {KEY4_PORT,  KEY4_PIN},
    {KEY5_PORT,  KEY5_PIN},
    {KEY6_PORT,  KEY6_PIN},
    {KEY7_PORT,  KEY7_PIN},
    {KEY8_PORT,  KEY8_PIN},
    {KEY9_PORT,  KEY9_PIN},
    {KEY10_PORT, KEY10_PIN},
    {KEY11_PORT, KEY11_PIN},
    {KEY12_PORT, KEY12_PIN},
};

/* 全局事件标志位：在 1ms 中断（Key_Tick）里写，在主循环（Key_Check）里读 */
static volatile uint8_t Key_Flag[KEY_COUNT];

/* =====================================================================
 * 底层硬件读取
 * ===================================================================== */
/* 读取按键实时物理电平：返回 1 = 按下，0 = 松开 */
uint8_t Key_GetLevel(uint8_t n)
{
    if (n >= KEY_COUNT) return 0U;

#if KEY_ACTIVE_LOW
    /* 低电平有效（按下接 GND）：读到 RESET(低电平) 算按下 */
    return (HAL_GPIO_ReadPin(Key_Pin[n].port, Key_Pin[n].pin) == GPIO_PIN_RESET) ? 1U : 0U;
#else
    /* 高电平有效（按下接 VCC）：读到 SET(高电平) 算按下 */
    return (HAL_GPIO_ReadPin(Key_Pin[n].port, Key_Pin[n].pin) == GPIO_PIN_SET) ? 1U : 0U;
#endif
}

/* =====================================================================
 * 初始化与状态清理
 * ===================================================================== */
void Key_Init(void)
{
    /* 引脚已由 CubeMX 配置为输入+上拉/下拉，这里只需清空标志位 */
    Key_Clear();
}

/* 清空所有按键的事件标志位 */
void Key_Clear(void)
{
    uint32_t primask = __get_PRIMASK(); /* 保存当前中断状态 */

    __disable_irq();                    /* 关中断：防止在清空时被定时器中断打断 */
    for (uint8_t i = 0; i < KEY_COUNT; i++)
    {
        Key_Flag[i] = 0U;
    }
    __set_PRIMASK(primask);             /* 恢复之前的中断状态 */
}

/* =====================================================================
 * 事件读取与虚拟注入
 * ===================================================================== */
/* 查询按键事件（主循环调用），查询后自动清除事件标志 */
uint8_t Key_Check(uint8_t n, uint8_t event)
{
    uint8_t  ret = 0U;
    uint32_t primask;

    if (n >= KEY_COUNT) return 0U;

    /* --- 临界区保护 --- */
    /* 为什么要关中断？如果在读取和清空标志位之间，中断突然发生并设置了新标志位，
       退出中断后标志位被清掉，就会发生“丢按键”现象 */
    primask = __get_PRIMASK();
    __disable_irq();

    if (Key_Flag[n] & event)
    {
        if (event != KEY_HOLD) /* KEY_HOLD 是“状态”，只要按着就一直有，不能清空 */
        {
            Key_Flag[n] &= (uint8_t)~event; /* 清除该动作事件（防止重复执行） */
        }
        ret = 1U;
    }
    __set_PRIMASK(primask);                 /* 恢复中断 */

    return ret;
}

/* 注入虚拟按键事件：当蓝牙 App 或无线遥控发来指令时，模拟按下按键 */
void Key_Trigger(uint8_t n, uint8_t event)
{
    uint32_t primask;
    if (n >= KEY_COUNT) return;

    primask = __get_PRIMASK();
    __disable_irq();
    Key_Flag[n] |= event;
    __set_PRIMASK(primask);
}

/* =====================================================================
 * 核心状态机：必须每 1ms 调用一次（放 TIM1 中断回调里）
 * ===================================================================== */
/**
 * 状态机流转图：
 * [0:空闲] --(检测到按下)--> [1:按下中]
 *                              |--(不到1秒松手)--> [2:已松手] --(等到单击窗口结束)--> 触发单击 --> [0:空闲]
 *                              |--(按住超过1秒)--> [4:长按连发] --(松手)--> [0:空闲]
 */
void Key_Tick(void)
{
    static uint8_t  curr[KEY_COUNT];   /* 当前读到的电平(1按下/0松开) */
    static uint8_t  prev[KEY_COUNT];   /* 上一次读到的电平，用来算“边沿” */
    static uint8_t  state[KEY_COUNT];  /* 状态机状态标志 */
    static uint16_t time[KEY_COUNT];   /* 每个按键的倒计时器（ms） */
    static uint8_t  scan_cnt = 0U;     /* 20ms 分频计数器 */

    /* 第 1 步：每 1ms 把所有计时器减 1 */
    for (uint8_t i = 0; i < KEY_COUNT; i++)
    {
        if (time[i] > 0U) time[i]--;
    }

    /* 第 2 步：每 20ms 才去真正读一次硬件引脚（滤除抖动） */
    if (++scan_cnt < KEY_SCAN_MS) return;
    scan_cnt = 0U;

    for (uint8_t i = 0; i < KEY_COUNT; i++)
    {
        prev[i] = curr[i];             /* 记录上次电平 */
        curr[i] = Key_GetLevel(i);     /* 获取当前电平 */

        /* --- 基础状态与边沿事件 --- */
        if (curr[i]) { Key_Flag[i] |=  KEY_HOLD; } /* 一直按住就不断置位 HOLD 状态 */
        else         { Key_Flag[i] &= (uint8_t)~KEY_HOLD; }

        if (curr[i] && !prev[i])  { Key_Flag[i] |= KEY_DOWN; } /* 刚按下的瞬间 */
        if (!curr[i] && prev[i])  { Key_Flag[i] |= KEY_UP; }   /* 刚松手的瞬间 */

        /* --- 复杂动作状态机 --- */
        switch (state[i])
        {
        case 0: /* 【空闲状态】 */
            if (curr[i]) /* 突然发现按下了 */
            {
                time[i]  = KEY_LONG_MS;  /* 启动长按倒计时 (1000ms) */
                state[i] = 1U;           /* 跳转到“按下中” */
            }
            break;

        case 1: /* 【按下中】等待长按触发，或中途松手 */
            if (!curr[i]) /* 还没到 1 秒就松手了 */
            {
                time[i]  = KEY_DOUBLE_MS; /* 开启双击窗口倒计时(当前为0) */
                state[i] = 2U;            /* 跳转到“已松手” */
            }
            else if (time[i] == 0U) /* 倒计时结束，说明按住超过 1 秒了 */
            {
                time[i]  = KEY_REPEAT_MS; /* 重置倒计时，用于接下来的“连发” */
                Key_Flag[i] |= KEY_LONG;  /* 触发一次长按事件 */
                state[i] = 4U;            /* 跳转到“长按连发” */
            }
            break;

        case 2: /* 【已松手】等待双击的第二击，或确认是单击 */
            if (curr[i]) /* 在双击窗口内又按下了 */
            {
                Key_Flag[i] |= KEY_DOUBLE; /* 触发双击事件 */
                state[i] = 3U;             /* 跳转到“双击第二击按住” */
            }
            else if (time[i] == 0U) /* 倒计时结束，确认没有第二击了 */
            {
                Key_Flag[i] |= KEY_SINGLE; /* 触发单击事件 */
                state[i] = 0U;             /* 回到空闲 */
            }
            break;

        case 3: /* 【双击第二击按住】等待这次松手 */
            if (!curr[i])
            {
                state[i] = 0U; /* 松手后直接回空闲，不再识别三击 */
            }
            break;

        case 4: /* 【长按保持】按住不放时，不断连发 */
            if (!curr[i]) /* 松手了，结束长按 */
            {
                state[i] = 0U;
            }
            else if (time[i] == 0U) /* 每隔 100ms 触发一次 */
            {
                time[i]  = KEY_REPEAT_MS;
                Key_Flag[i] |= KEY_REPEAT; /* 触发连发事件 */
            }
            break;

        default:
            state[i] = 0U;
            break;
        }
    }
}

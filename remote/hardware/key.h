//
// Created by wyt161 on 2026/10/18.
//

#ifndef PHC_KEY_H
#define PHC_KEY_H

#include "main.h"

/* =====================================================================
 * 1. 硬件与引脚配置区
 * ===================================================================== */
#define KEY_COUNT           12U      /* 按键总数量 */

/* 按键索引（用于 Key_Check(KEY_1, ...) 等函数的第 1 个参数） */
#define KEY_1               0U      /* 对应数组下标 0 */
#define KEY_2               1U      /* 对应数组下标 1 */
#define KEY_3               2U      /* 对应数组下标 2 */
#define KEY_4               3U      /* 对应数组下标 3 */
#define KEY_5               4U
#define KEY_6               5U
#define KEY_7               6U
#define KEY_8               7U
#define KEY_9               8U
#define KEY_10              9U
#define KEY_11              10U
#define KEY_12              11U

/*
 * 引脚映射：
 * 这里直接使用了 CubeMX 中 User Label (K1, K2...) 生成的宏。
 * 好处：如果要换引脚，只需在 CubeMX 里重新连线并生成代码，这里完全不用改！
 * 注意：需确保 CubeMX 里对应的 GPIO 配置了 Pull-up (上拉) 或 Pull-down。
 */
/* 引脚映射：物理键 1~12 实际接在 CubeMX 的 K3,K4,K7,K8,K9,K12,K5,K6,K10,K11,K1,K2 引脚上 */
#define KEY1_PORT           K3_GPIO_Port
#define KEY1_PIN            K3_Pin
#define KEY2_PORT           K4_GPIO_Port
#define KEY2_PIN            K4_Pin
#define KEY3_PORT           K7_GPIO_Port
#define KEY3_PIN            K7_Pin
#define KEY4_PORT           K8_GPIO_Port
#define KEY4_PIN            K8_Pin
#define KEY5_PORT           K9_GPIO_Port
#define KEY5_PIN            K9_Pin
#define KEY6_PORT           K12_GPIO_Port
#define KEY6_PIN            K12_Pin
#define KEY7_PORT           K5_GPIO_Port
#define KEY7_PIN            K5_Pin
#define KEY8_PORT           K6_GPIO_Port
#define KEY8_PIN            K6_Pin
#define KEY9_PORT           K10_GPIO_Port
#define KEY9_PIN            K10_Pin
#define KEY10_PORT          K11_GPIO_Port
#define KEY10_PIN           K11_Pin
#define KEY11_PORT          K1_GPIO_Port
#define KEY11_PIN           K1_Pin
#define KEY12_PORT          K2_GPIO_Port
#define KEY12_PIN           K2_Pin

/*
 * 按键有效电平：
 * 1 = 低电平按下（通常是引脚接按键，按键另一端接 GND，CubeMX 需配 Pull-up）
 * 0 = 高电平按下（通常是引脚接按键，按键另一端接 VCC，CubeMX 需配 Pull-down）
 */
#define KEY_ACTIVE_LOW      1


/* =====================================================================
 * 2. 事件标志位（按位定义，可以组合使用）
 * 使用 1 字节 (uint8_t) 的不同 Bit 表示不同状态，互不干扰
 * ===================================================================== */
#define KEY_HOLD            0x01U   /* [状态] 只要一直按着，这个位就一直为 1。Key_Check 读取后【不会】清零 */
#define KEY_DOWN            0x02U   /* [瞬间] 刚按下去的那一瞬间（下降沿），只触发一次 */
#define KEY_UP              0x04U   /* [瞬间] 刚松开的那一瞬间（上升沿），只触发一次 */
#define KEY_SINGLE          0x08U   /* [动作] 单击确认（按下并松开后触发） */
#define KEY_DOUBLE          0x10U   /* [动作] 双击确认（默认关闭，若要启用需改 key.c 里的 KEY_DOUBLE_MS） */
#define KEY_LONG            0x20U   /* [动作] 长按触发（按住满 1 秒的那一瞬间触发一次） */
#define KEY_REPEAT          0x40U   /* [动作] 长按连发（长按 1 秒后，每过 100ms 连续触发一次） */


/* =====================================================================
 * 3. 用户接口函数
 * ===================================================================== */

/**
 * @brief 按键初始化
 * @note  因为引脚已经由 CubeMX (MX_GPIO_Init) 配置好了，这里主要就是清空一下所有事件标志位。
 */
void    Key_Init(void);

/**
 * @brief 核心状态机轮询函数
 * @note  【非常重要】必须放在 TIM1 的 1ms 中断回调 (HAL_TIM_PeriodElapsedCallback) 里，每 1ms 调用一次！
 */
void    Key_Tick(void);

/**
 * @brief 查询按键事件（主循环里用）
 * @param n 按键索引 (KEY_1 ~ KEY_4)
 * @param event 要查询的事件 (KEY_SINGLE, KEY_LONG 等)
 * @return 1 = 事件已发生，0 = 没发生
 * @note  除了 KEY_HOLD 之外，查询过一次后对应的标志位会自动清零（防止重复触发）。
 */
uint8_t Key_Check(uint8_t n, uint8_t event);

/**
 * @brief 清除所有按键的所有事件标志位
 * @note  比如从菜单切回主界面时，调用一下清空残留的按键事件。
 */
void    Key_Clear(void);

/**
 * @brief 读取当前实时物理电平
 * @param n 按键索引 (KEY_1 ~ KEY_4)
 * @return 1 = 当前正被按下，0 = 当前松开
 */
uint8_t Key_GetLevel(uint8_t n);

/**
 * @brief 注入虚拟事件（软件模拟按键）
 * @param n 按键索引 (KEY_1 ~ KEY_4)
 * @param event 要触发的事件 (KEY_SINGLE 等)
 * @note  当蓝牙 App 或遥控器发来指令时，调用此函数，效果等同于用户按下了物理按键。
 */
void    Key_Trigger(uint8_t n, uint8_t event);

#endif

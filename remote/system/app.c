// //
// // Created by wyt161 on 2026/10/22.
// //
//
// #include "app.h"
//
// #include <stdio.h>
//
// #include "oled.h"
// #include "AD.h"
// #include "key.h"
// #include "NRF24L01.h"
// #include "timer.h"
//
// uint8_t KeyNum;
// uint16_t AD_LH, AD_LV, AD_RH, AD_RV;
// int8_t LH, LV, RH, RV, KEY;
//
// // --- 遥控器全局状态变量 ---
// uint8_t EditMode = 0;       // 0=驾驶, 1=调参
// uint8_t CurrPID = 0;        // 0=Angle, 1=Speed, 2=Turn
// uint8_t CurrParam = 0;      // 0=Kp, 1=Ki, 2=Kd
// uint8_t IsLocked = 0;       // 0=未锁定(可切换), 1=锁定(可加减)
// float StepSize = 0.01f;     // 默认步长
//
// float display_kp = 0.0f, display_ki = 0.0f, display_kd = 0.0f;
//
// volatile uint8_t joystickFlag = 0;
// uint8_t SendFlag;
//
// // void joystick (void)
// // {
// //     /* ---- 锁存显示用 ---- */
// //     static int8_t   display_key  = 0;
// //     static uint32_t key_tick     = 0;
// //
// //     /* ---- 1. 按键检测 ---- */
// //     if (Key_Check(KEY_1, KEY_SINGLE))
// //     {
// //         KEY = 1;
// //     }
// //     else if (Key_Check(KEY_2, KEY_SINGLE))
// //     {
// //         KEY = 2;
// //     }
// //
// //     AD_LH = AD_GetValue(ADC_CHANNEL_0);
// //     AD_LV = AD_GetValue(ADC_CHANNEL_1);
// //     AD_RH = AD_GetValue(ADC_CHANNEL_2);
// //     AD_RV = AD_GetValue(ADC_CHANNEL_3);
// //
// //     LH = (AD_LH - 2048) / 2049.0 * 101;
// //     LV = (AD_LV - 2048) / 2049.0 * 101;
// //     RH = (AD_RH - 2048) / 2049.0 * 101;
// //     RV = (AD_RV - 2048) / 2049.0 * 101;
// //
// //     if (LH>= -3 && LH <= 3) LH = 0;
// //     if (LV>= -3 && LV <= 3) LV = 0;
// //     if (RH>= -3 && RH <= 3) RH = 0;
// //     if (RV>= -3 && RV <= 3) RV = 0;
// //
// //     if (joystickFlag == 1)
// //     {
// //         NRF24L01_TxPacket[0] = 0x00;
// //         NRF24L01_TxPacket[1] = LH;
// //         NRF24L01_TxPacket[2] = LV;
// //         NRF24L01_TxPacket[3] = RH;
// //         NRF24L01_TxPacket[4] = RV;
// //         NRF24L01_TxPacket[5] = KEY;
// //
// //         SendFlag = NRF24L01_Send();
// //         joystickFlag = 0;
// //
// //         if (SendFlag == 1)
// //         {
// //             if (KEY != 0)                       // ★ 只有真有按键才锁存
// //             {
// //                 display_key = KEY;
// //                 key_tick    = Timer_GetTick();
// //             }
// //             KEY = 0;
// //         }
// //     }
// //
// //     static uint32_t last_oled_tick = 0;
// //     if (Timer_GetTick() - last_oled_tick < 50) return; // 每50ms刷新一次屏幕
// //     last_oled_tick = Timer_GetTick();
// //
// //     /* 1 秒后自动清掉显示（想一直显示就删掉这行） */
// //     if (display_key != 0 && Timer_GetTick() - key_tick > 1000)
// //     {
// //         display_key = 0;
// //     }
// //
// //     OLED_NewFrame();
// //     char buf[30];
// //
// //     snprintf(buf, sizeof(buf), "lh:%+04d", (int)LH);
// //     OLED_PrintASCIIString(0,  0, buf, &afont8x6, OLED_COLOR_NORMAL);
// //
// //     snprintf(buf, sizeof(buf), "rh:%+04d", (int)RH);
// //     OLED_PrintASCIIString(64,  0, buf, &afont8x6, OLED_COLOR_NORMAL);
// //
// //     snprintf(buf, sizeof(buf), "lv:%+04d", (int)LV);
// //     OLED_PrintASCIIString(0,  16, buf, &afont8x6, OLED_COLOR_NORMAL);
// //
// //     snprintf(buf, sizeof(buf), "rv:%+04d", (int)RV);
// //     OLED_PrintASCIIString(64,  16, buf, &afont8x6, OLED_COLOR_NORMAL);
// //
// //     /* ★ 显示锁存值 + 发送状态，一眼确认"发出去了没有" */
// //     snprintf(buf, sizeof(buf), "K:%d S:%d", display_key, SendFlag);
// //     OLED_PrintASCIIString(0, 32, buf, &afont8x6, OLED_COLOR_NORMAL);
// //
// //     OLED_ShowFrame();
// // }
//
// void joystick_2 (void)
// {
//     // ================= 0. 最高优先级：接收小车回传的数据 =================
//     // 放在最前面，只要小车发回来了，立刻接收解析，绝不漏包
//     if (NRF24L01_Receive() == 1)
//     {
//         if (NRF24L01_RxPacket[0] == 0xAA) // 校验小车回传的帧头
//         {
//             int16_t kp_recv = (NRF24L01_RxPacket[1] << 8) | NRF24L01_RxPacket[2];
//             int16_t ki_recv = (NRF24L01_RxPacket[3] << 8) | NRF24L01_RxPacket[4];
//             int16_t kd_recv = (NRF24L01_RxPacket[5] << 8) | NRF24L01_RxPacket[6];
//
//             display_kp = kp_recv / 100.0f;
//             display_ki = ki_recv / 100.0f;
//             display_kd = kd_recv / 100.0f;
//         }
//     }
//
//     // ================= 1. 按键逻辑处理 =================
//     if (Key_Check(KEY_10, KEY_SINGLE))
//     {
//         EditMode = !EditMode;
//         KEY = 0;
//         IsLocked = 0; // 切模式时默认解除锁定
//     }
//
//     if (EditMode == 0 && Key_Check(KEY_9, KEY_SINGLE))
//     {
//         KEY = 1;
//     }
//
//     int8_t adjust = 0;
//     if (EditMode == 1)
//     {
//         if (Key_Check(KEY_8, KEY_SINGLE))
//         {
//             IsLocked = !IsLocked;
//         }
//
//         if (!IsLocked)
//         {
//             if (Key_Check(KEY_3, KEY_SINGLE)) CurrPID = (CurrPID + 2) % 3;
//             if (Key_Check(KEY_4, KEY_SINGLE)) CurrPID = (CurrPID + 1) % 3;
//             if (Key_Check(KEY_1, KEY_SINGLE)) CurrParam = (CurrParam + 2) % 3;
//             if (Key_Check(KEY_2, KEY_SINGLE)) CurrParam = (CurrParam + 1) % 3;
//
//             if (Key_Check(KEY_7, KEY_SINGLE))
//             {
//                 if (StepSize == 0.01f) StepSize = 0.1f;
//                 else StepSize = 0.01f;
//             }
//         }
//         else
//         {
//             if (Key_Check(KEY_5, KEY_SINGLE | KEY_REPEAT)) adjust = 1;
//             if (Key_Check(KEY_6, KEY_SINGLE | KEY_REPEAT)) adjust = -1;
//         }
//     }
//
//     // ================= 2. 摇杆采集 =================
//     AD_LH = AD_GetValue(ADC_CHANNEL_0);
//     AD_LV = AD_GetValue(ADC_CHANNEL_1);
//     AD_RH = AD_GetValue(ADC_CHANNEL_2);
//     AD_RV = AD_GetValue(ADC_CHANNEL_3);
//
//     LH = (AD_LH - 2048) / 2049.0 * 101;
//     LV = (AD_LV - 2048) / 2049.0 * 101;
//     RH = (AD_RH - 2048) / 2049.0 * 101;
//     RV = (AD_RV - 2048) / 2049.0 * 101;
//
//     if (LH>= -3 && LH <= 3) LH = 0;
//     if (LV>= -3 && LV <= 3) LV = 0;
//     if (RH>= -3 && RH <= 3) RH = 0;
//     if (RV>= -3 && RV <= 3) RV = 0;
//
//     // ================= 3. 打包发送 =================
//     if (joystickFlag == 1)
//     {
//         NRF24L01_TxPacket[0] = 0x00;
//         NRF24L01_TxPacket[1] = LV;
//         NRF24L01_TxPacket[2] = RH;
//
//         NRF24L01_TxPacket[3] = 0;
//         NRF24L01_TxPacket[4] = 0;
//         NRF24L01_TxPacket[5] = KEY;
//
//         NRF24L01_TxPacket[6] = EditMode;
//         NRF24L01_TxPacket[7] = (CurrPID << 4) | CurrParam;
//         NRF24L01_TxPacket[8] = adjust;
//         NRF24L01_TxPacket[9] = (StepSize == 0.1f) ? 1 : 0;
//
//         SendFlag = NRF24L01_Send();
//         joystickFlag = 0;
//         if (SendFlag == 1) KEY = 0;
//     }
//
//     // ================= 4. 遥控器屏幕显示 =================
//     static uint32_t last_oled_tick = 0;
//     if (Timer_GetTick() - last_oled_tick < 50) return; // 50ms刷新一次
//     last_oled_tick = Timer_GetTick();
//
//     OLED_NewFrame();
//     char buf[30];
//
//     if (EditMode == 0)
//     {
//         snprintf(buf, sizeof(buf), "== DRIVE MODE ==");
//         OLED_PrintASCIIString(0, 0, buf, &afont8x6, OLED_COLOR_NORMAL);
//         snprintf(buf, sizeof(buf), "LV:%+04d RH:%+04d", LV, RH);
//         OLED_PrintASCIIString(0, 16, buf, &afont8x6, OLED_COLOR_NORMAL);
//     }
//     else
//     {
//         const char* pid_names[] = {"Angle", "Speed", "Turn"};
//         const char* param_names[] = {"Kp", "Ki", "Kd"};
//
//         // 第 0 行：显示当前状态是“选择中(SEL)”还是“已锁定(LOCK)”
//         snprintf(buf, sizeof(buf), "== TUNING %s ==", IsLocked ? "LOCK" : "SEL");
//         OLED_PrintASCIIString(0, 0, buf, &afont8x6, OLED_COLOR_NORMAL);
//
//         // 第 16 行：显示当前选中的环和参数，以及步长
//         snprintf(buf, sizeof(buf), "%s-%s Step:%.2f", pid_names[CurrPID], param_names[CurrParam], StepSize);
//         OLED_PrintASCIIString(0, 16, buf, &afont8x6, OLED_COLOR_NORMAL);
//
//         // 第 32 行：显示小车回传的实际数值 (选中的高亮)
//         if (CurrParam == 0) snprintf(buf, sizeof(buf), ">Kp:%.2f", display_kp);
//         else                snprintf(buf, sizeof(buf), " Kp:%.2f", display_kp);
//         OLED_PrintASCIIString(0, 32, buf, &afont8x6, OLED_COLOR_NORMAL);
//
//         // 第 48 行：显示剩下的实际数值 (选中的高亮)
//         if (CurrParam == 1) snprintf(buf, sizeof(buf), ">Ki:%.2f Kd:%.2f", display_ki, display_kd);
//         else if (CurrParam == 2) snprintf(buf, sizeof(buf), " Ki:%.2f>Kd:%.2f", display_ki, display_kd);
//         else snprintf(buf, sizeof(buf), " Ki:%.2f Kd:%.2f", display_ki, display_kd);
//         OLED_PrintASCIIString(0, 48, buf, &afont8x6, OLED_COLOR_NORMAL);
//     }
//     OLED_ShowFrame();
// }
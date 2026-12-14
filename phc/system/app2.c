//
// Created by wyt161 on 2026/10/26.
//

#include "app2.h"
#include "MPU6050.h"
#include "timer.h"     /* Timer_GetTick()、DebugFlag */
#include "oled.h"
#include "font.h"
#include "Serial.h"
#include <math.h>
#include <stdio.h>
#include "NRF24L01.h"
#include "BlueSerial.h"
#include "key.h"
#include "pid.h"
#include "led.h"

int8_t g_LH = 0, g_LV = 0, g_RH = 0, g_RV = 0, g_KEY = 0;

// PID_t AnglePID = {
//     .Kp = 5,
//     .Ki = 0.1,
//     .Kd = 5,
//
//     .OutMax = 100,
//     .OutMin = -100,
//
//     .OutOffset = 4,
//
//     };//角度环
//
// PID_t SpeedPID = {					//角度环PID结构体变量，定义的时候同时给部分成员赋初值
//     .Kp = 2,						//比例项权重
//     .Ki = 0.05,						//积分项权重
//     .Kd = 0,
//
//     .OutMax = 6,     // ★ 重点：最大只允许它让车倾斜 6 度！
//     .OutMin = -6,
//
//     .OutMax = 20,					//输出限幅的最大值
//     .OutMin = -20,					//输出限幅的最小值
// };
//
// PID_t TurnPID = {					//转向环PID结构体变量，定义的时候同时给部分成员赋初值
//     .Kp = 4,						//比例项权重
//     .Ki = 0,						//积分项权重
//     .Kd = 1,						//微分项权重
//
//     .OutMax = 30,					//输出限幅的最大值
//     .OutMin = -30,					//输出限幅的最小值
// };

//----------------------------------------------------------//
PID_t AnglePID = {
    .Kp = 0,
    .Ki = 0,
    .Kd = 0,
    };//角度环

PID_t SpeedPID = {					//角度环PID结构体变量，定义的时候同时给部分成员赋初值
    .Kp = 0,						//比例项权重
    .Ki = 0,						//积分项权重
    .Kd = 0,					//输出限幅的最小值
};

PID_t TurnPID = {					//转向环PID结构体变量，定义的时候同时给部分成员赋初值
    .Kp = 0,						//比例项权重
    .Ki = 0,						//积分项权重
    .Kd = 0,						//微分项权重//输出限幅的最小值
};


void Angle_Test(void)
{
    char buf[24];

    OLED_NewFrame();

    // snprintf(buf, sizeof(buf), "%+06d", AX);
    // OLED_PrintASCIIString(0, 0, buf, &afont16x8, OLED_COLOR_NORMAL);
    // snprintf(buf, sizeof(buf), "%+06d", AY);
    // OLED_PrintASCIIString(0, 16, buf, &afont16x8, OLED_COLOR_NORMAL);
    // snprintf(buf, sizeof(buf), "%+06d", AZ);
    // OLED_PrintASCIIString(0, 32, buf, &afont16x8, OLED_COLOR_NORMAL);
    //
    // snprintf(buf, sizeof(buf), "%+06d", GX);
    // OLED_PrintASCIIString(64, 0, buf, &afont16x8, OLED_COLOR_NORMAL);
    // snprintf(buf, sizeof(buf), "GY:%+06d", GY);
    // OLED_PrintASCIIString(64, 16, buf, &afont16x8, OLED_COLOR_NORMAL);
    snprintf(buf, sizeof(buf), "%+06d", GZ);
    OLED_PrintASCIIString(64, 32, buf, &afont16x8, OLED_COLOR_NORMAL);

    // snprintf(buf, sizeof(buf), ":%+08.2f", AngleAcc);
    // OLED_PrintASCIIString(0, 0, buf, &afont16x8, OLED_COLOR_NORMAL);
    // snprintf(buf, sizeof(buf), ":%+08.2f", AngleGyro);
    // OLED_PrintASCIIString(0, 16, buf, &afont16x8, OLED_COLOR_NORMAL);
    // snprintf(buf, sizeof(buf), ":%+08.2f", Angle);
    // OLED_PrintASCIIString(0, 32, buf, &afont16x8, OLED_COLOR_NORMAL);
    //
    // // 放在 main 里的 while(1) 里
    // snprintf(buf, sizeof(buf), "1:%+04d 2:%+04d", (int)NRF24L01_RxPacket[1], (int)NRF24L01_RxPacket[2]);
    // OLED_PrintASCIIString(0, 48, buf, &afont8x6, OLED_COLOR_NORMAL);
    // snprintf(buf, sizeof(buf), "3:%+04d 4:%+04d", (int)NRF24L01_RxPacket[3], (int)NRF24L01_RxPacket[4]);
    // OLED_PrintASCIIString(0, 56, buf, &afont8x6, OLED_COLOR_NORMAL);

    OLED_ShowFrame();

}

void Angle_Test_2(void)
{
    static uint32_t last = 0;
    // 限速刷新，100ms刷一次，不然数字跳变太快看不清
    if (Timer_GetTick() - last < 100) return;
    last = Timer_GetTick();

    char buf[32];
    OLED_NewFrame();

    // 1. 角度和目标角度 (看直立环)
    snprintf(buf, sizeof(buf), "Ang:%+05.1f Tgt:%+05.1f", Angle, AnglePID.Target);
    OLED_PrintASCIIString(0, 0, buf, &afont8x6, OLED_COLOR_NORMAL);

    // 2. 速度实际值和速度环输出 (看速度环)
    snprintf(buf, sizeof(buf), "Spd:%+05.2f Out:%+05.1f", AveSpeed, SpeedPID.Out);
    OLED_PrintASCIIString(0, 16, buf, &afont8x6, OLED_COLOR_NORMAL);

    // 3. 最终平均 PWM (看电机实际有没有出力)
    snprintf(buf, sizeof(buf), "PWM:%+05.0f", AvePWM);
    OLED_PrintASCIIString(0, 32, buf, &afont8x6, OLED_COLOR_NORMAL);

    // 4. 左右轮实际速度 (检查编码器正负)
    snprintf(buf, sizeof(buf), "L:%+05.2f R:%+05.2f", LeftSpeed, RightSpeed);
    OLED_PrintASCIIString(0, 48, buf, &afont8x6, OLED_COLOR_NORMAL);

    OLED_ShowFrame();
}

void Key_set(void)
{
    if (Key_Check(0, KEY_SINGLE))
    {
        if (RunFlag == 0)
        {
            PID_Init(&AnglePID);
            RunFlag = 1;
        }
        else
        {
            RunFlag = 0;
        }
    }
}

void Joystick_Set(void)
{
    if (NRF24L01_Receive() == 1)
    {
        extern volatile uint16_t Serial_Timeout;
        Serial_Timeout = 0;

        if (NRF24L01_RxPacket[0] == 0x00)
        {
            // 根据你的实测结果直接读取：
            // RxPacket[1] 对应左摇杆上下 (-100 到 100)
            // RxPacket[2] 对应右摇杆左右 (-100 到 100)
            int8_t forward_val = (int8_t)NRF24L01_RxPacket[1]; // 强转后，156会变成 -100
            int8_t turn_val    = (int8_t)NRF24L01_RxPacket[2];

            uint8_t KEY = NRF24L01_RxPacket[5];

            // 按键启停
            if (KEY == 1)
            {
                if (RunFlag == 0) { PID_Init(&AnglePID); RunFlag = 1; }
                else              { RunFlag = 0; }
            }

            // 摇杆控制逻辑
            if (RunFlag)
            {
                // 1. 死区处理 (±5以内视为0)
                if (forward_val > -5 && forward_val < 5) forward_val = 0;
                if (turn_val > -5 && turn_val < 5) turn_val = 0;

                // 2. 前后控制
                // 如果推前，车却往后退，就在下面加个负号：-forward_val / 25.0f
                AnglePID.Target = forward_val / 25.0f;

                // 3. 转向控制
                // 如果推右，车却往左转，就在下面加个负号：-turn_val / 3
                int16_t temp_dif = turn_val / 3;

                // 限幅
                if (temp_dif > 50)  temp_dif = 50;
                if (temp_dif < -50) temp_dif = -50;
                DifPWM = temp_dif;
            }
            else
            {
                AnglePID.Target = 0;
                DifPWM = 0;
            }
        }
    }
}

void Remote_Update(void)
{
    // 1. 解析遥控器数据
    g_LV  = (int8_t)NRF24L01_RxPacket[1];
    g_RH  = (int8_t)NRF24L01_RxPacket[2];
    g_KEY = (int8_t)NRF24L01_RxPacket[5];

    uint8_t edit_mode = NRF24L01_RxPacket[6];
    uint8_t target_xy = NRF24L01_RxPacket[7];
    int8_t  adjust    = (int8_t)NRF24L01_RxPacket[8];
    uint8_t step_type = NRF24L01_RxPacket[9];

    uint8_t curr_pid   = (target_xy >> 4) & 0x0F;
    uint8_t curr_param = target_xy & 0x0F;

    // 2. 启停按键
    if (g_KEY == 1)
    {
        if (RunFlag == 0) { PID_Init(&AnglePID); PID_Init(&SpeedPID); PID_Init(&TurnPID); RunFlag = 1; }
        else { RunFlag = 0; }
    }

    // 3. ★ 处理调参（不 return，不屏蔽驾驶！）
    // 只要遥控器发了 adjust 指令，且开启了运行，就直接改参数
    if (adjust != 0 && RunFlag)
    {
        float step = (step_type == 1) ? 0.1f : 0.01f;

        PID_t *target_pid = NULL;
        if (curr_pid == 0) target_pid = &AnglePID;
        else if (curr_pid == 1) target_pid = &SpeedPID;
        else if (curr_pid == 2) target_pid = &TurnPID;

        if (target_pid != NULL)
        {
            if (curr_param == 0) { target_pid->Kp += adjust * step; if (target_pid->Kp < 0) target_pid->Kp = 0; }
            else if (curr_param == 1) { target_pid->Ki += adjust * step; if (target_pid->Ki < 0) target_pid->Ki = 0; }
            else if (curr_param == 2) { target_pid->Kd += adjust * step; if (target_pid->Kd < 0) target_pid->Kd = 0; }
        }
    }

    // 4. ★ 正常驾驶逻辑（一直生效）
    if (RunFlag)
    {
        if (g_LV > -5 && g_LV < 5) g_LV = 0;
        if (g_RH > -5 && g_RH < 5) g_RH = 0;

        SpeedPID.Target = g_LV / 25.0f; // 推杆速度
        DifPWM = g_RH / 4;              // 推杆转向
    }
    else
    {
        SpeedPID.Target = 0;
        DifPWM = 0;
    }

    // 5. 回传最新 PID 值给遥控器屏幕
    NRF24L01_TxPacket[0] = 0xAA;
    PID_t *send_pid = &AnglePID;
    if (curr_pid == 1) send_pid = &SpeedPID;
    else if (curr_pid == 2) send_pid = &TurnPID;

    int16_t kp_send = (int16_t)(send_pid->Kp * 100.0f + 0.5f);
    int16_t ki_send = (int16_t)(send_pid->Ki * 100.0f + 0.5f);
    int16_t kd_send = (int16_t)(send_pid->Kd * 100.0f + 0.5f);

    NRF24L01_TxPacket[1] = (kp_send >> 8) & 0xFF; NRF24L01_TxPacket[2] = kp_send & 0xFF;
    NRF24L01_TxPacket[3] = (ki_send >> 8) & 0xFF; NRF24L01_TxPacket[4] = ki_send & 0xFF;
    NRF24L01_TxPacket[5] = (kd_send >> 8) & 0xFF; NRF24L01_TxPacket[6] = kd_send & 0xFF;

    NRF24L01_Send();
}

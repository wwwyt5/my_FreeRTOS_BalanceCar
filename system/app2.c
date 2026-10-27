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

PID_t AnglePID = {
    .Kp = 3,
    .Ki = 0.12,
    .Kd = 2,

    .OutMax = 100,
    .OutMin = -100,

    .OutOffset = 3,
    };//角度环

PID_t SpeedPID = {					//角度环PID结构体变量，定义的时候同时给部分成员赋初值
    .Kp = 2,						//比例项权重
    .Ki = 0.05,						//积分项权重
    .Kd = 0,						//微分项权重

    .OutMax = 20,					//输出限幅的最大值
    .OutMin = -20,					//输出限幅的最小值
};

PID_t TurnPID = {					//转向环PID结构体变量，定义的时候同时给部分成员赋初值
    .Kp = 3,						//比例项权重
    .Ki = 0,						//积分项权重
    .Kd = 0.5,						//微分项权重

    .OutMax = 30,					//输出限幅的最大值
    .OutMin = -30,					//输出限幅的最小值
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
    // snprintf(buf, sizeof(buf), "%+06d", GZ);
    // OLED_PrintASCIIString(64, 32, buf, &afont16x8, OLED_COLOR_NORMAL);

    snprintf(buf, sizeof(buf), ":%+08.2f", AngleAcc);
    OLED_PrintASCIIString(0, 0, buf, &afont16x8, OLED_COLOR_NORMAL);
    snprintf(buf, sizeof(buf), ":%+08.2f", AngleGyro);
    OLED_PrintASCIIString(0, 16, buf, &afont16x8, OLED_COLOR_NORMAL);
    snprintf(buf, sizeof(buf), ":%+08.2f", Angle);
    OLED_PrintASCIIString(0, 32, buf, &afont16x8, OLED_COLOR_NORMAL);

    // 放在 main 里的 while(1) 里
    snprintf(buf, sizeof(buf), "1:%+04d 2:%+04d", (int)NRF24L01_RxPacket[1], (int)NRF24L01_RxPacket[2]);
    OLED_PrintASCIIString(0, 48, buf, &afont8x6, OLED_COLOR_NORMAL);
    snprintf(buf, sizeof(buf), "3:%+04d 4:%+04d", (int)NRF24L01_RxPacket[3], (int)NRF24L01_RxPacket[4]);
    OLED_PrintASCIIString(0, 56, buf, &afont8x6, OLED_COLOR_NORMAL);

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
    g_LH = (int8_t)NRF24L01_RxPacket[1];
    g_LV = (int8_t)NRF24L01_RxPacket[2];
    g_RH = (int8_t)NRF24L01_RxPacket[3];
    g_RV = (int8_t)NRF24L01_RxPacket[4];
    g_KEY= (int8_t)NRF24L01_RxPacket[5];

    SpeedPID.Target = g_LV / 50.0;
    TurnPID.Target = g_RH / 25.0;
}
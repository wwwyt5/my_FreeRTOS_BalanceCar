//
// Created by wyt161 on 2026/10/22.
//

#include "teset.h"

#include <stdio.h>

#include "AD.h"
#include "key.h"
#include "NRF24L01.h"
#include "oled.h"
#include "timer.h"


void OLED_Test(void)
{
    OLED_NewFrame();

    OLED_PrintString(0, 0, "test", &font16x16, OLED_COLOR_NORMAL);

    OLED_ShowFrame();
    HAL_Delay(500);
}

void Key_Test(void)
{
    OLED_NewFrame();

    /* 左列 K1~K6，右列 K7~K12 */
    const char *names[12] = {"K1","K2","K3","K4","K5","K6","K7","K8","K9","K10","K11","K12"};
    char line[10];

    for (uint8_t i = 0; i < 6; i++) {
        /* 左列：第 i 个键 */
        snprintf(line, sizeof(line), "%s:%s", names[i], Key_GetLevel(i) ? "DN" : "UP");
        OLED_PrintASCIIString(0, i * 8, line, &afont8x6, OLED_COLOR_NORMAL);

        /* 右列：第 i+6 个键 */
        snprintf(line, sizeof(line), "%s:%s", names[i + 6], Key_GetLevel(i + 6) ? "DN" : "UP");
        OLED_PrintASCIIString(64, i * 8, line, &afont8x6, OLED_COLOR_NORMAL);
    }

    /* 底部两行：最近一次事件 */
    static char evt[20] = "                ";
    for (uint8_t i = 0; i < 12; i++) {
        if (Key_Check(i, KEY_SINGLE)) { snprintf(evt, sizeof(evt), "%s SINGLE", names[i]); break; }
        if (Key_Check(i, KEY_LONG))   { snprintf(evt, sizeof(evt), "%s LONG",   names[i]); break; }
    }
    OLED_PrintASCIIString(0, 48, evt, &afont8x6, OLED_COLOR_NORMAL);

    OLED_ShowFrame();
    HAL_Delay(30);
}

void Timer_Test(void)
{
    /* USER CODE BEGIN 3 */
    OLED_NewFrame();

    char buf[22];

    /* 系统节拍：每 100ms 应增加约 100 */
    snprintf(buf, sizeof(buf), "tick:%lu", (unsigned long)Timer_GetTick());
    OLED_PrintASCIIString(0, 0, buf, &afont8x6, OLED_COLOR_NORMAL);

    /* 运行标志 */
    snprintf(buf, sizeof(buf), "Run:%d Dbg:%d", RunFlag, DebugFlag);
    OLED_PrintASCIIString(0, 8, buf, &afont8x6, OLED_COLOR_NORMAL);

    /* 按键实时电平（抽查 K1 和 K12） */
    snprintf(buf, sizeof(buf), "K1:%s K12:%s",
             Key_GetLevel(KEY_1)  ? "DN" : "UP",
             Key_GetLevel(KEY_12) ? "DN" : "UP");
    OLED_PrintASCIIString(0, 16, buf, &afont8x6, OLED_COLOR_NORMAL);

    /* 最近事件 */
    static char evt[20] = "                ";
    for (uint8_t i = 0; i < 12; i++) {
        if (Key_Check(i, KEY_SINGLE)) { snprintf(evt, sizeof(evt), "K%d SINGLE", i + 1); break; }
        if (Key_Check(i, KEY_LONG))   { snprintf(evt, sizeof(evt), "K%d LONG",   i + 1); break; }
    }
    OLED_PrintASCIIString(0, 48, evt, &afont8x6, OLED_COLOR_NORMAL);

    OLED_ShowFrame();
    HAL_Delay(100);
    /* USER CODE END 3 */
}

void AD_Test(void)
{
    OLED_NewFrame();

    char buf[22];
    uint16_t v0 = AD_GetValue(ADC_CHANNEL_0);
    uint16_t v1 = AD_GetValue(ADC_CHANNEL_1);
    uint16_t v2 = AD_GetValue(ADC_CHANNEL_2);
    uint16_t v3 = AD_GetValue(ADC_CHANNEL_3);


    snprintf(buf, sizeof(buf), "tick:%lu", (unsigned long)Timer_GetTick());
    OLED_PrintASCIIString(0, 32, buf, &afont8x6, OLED_COLOR_NORMAL);
    snprintf(buf, sizeof(buf), "PA0:%4u %5.2fV", v0, v0 * 3.3f / 4095.0f);
    OLED_PrintASCIIString(0,  0, buf, &afont8x6, OLED_COLOR_NORMAL);
    snprintf(buf, sizeof(buf), "PA1:%4u %5.2fV", v1, v1 * 3.3f / 4095.0f);
    OLED_PrintASCIIString(0,  8, buf, &afont8x6, OLED_COLOR_NORMAL);
    snprintf(buf, sizeof(buf), "PA2:%4u %5.2fV", v2, v2 * 3.3f / 4095.0f);
    OLED_PrintASCIIString(0, 16, buf, &afont8x6, OLED_COLOR_NORMAL);
    snprintf(buf, sizeof(buf), "PA3:%4u %5.2fV", v3, v3 * 3.3f / 4095.0f);
    OLED_PrintASCIIString(0, 24, buf, &afont8x6, OLED_COLOR_NORMAL);

    OLED_ShowFrame();
    HAL_Delay(100);
}

void NRF24L01_Test(void)
{
    OLED_NewFrame();
    char buf[22];
    /* 1. 读 CONFIG，判断模块是否在线 */
    uint8_t cfg    = NRF24L01_ReadReg(NRF24L01_CONFIG);
    uint8_t status = NRF24L01_ReadStatus();
    uint8_t fifo   = NRF24L01_ReadReg(NRF24L01_FIFO_STATUS);
    snprintf(buf, sizeof(buf), "CFG :0x%02X", cfg);
    OLED_PrintASCIIString(0,  0, buf, &afont8x6, OLED_COLOR_NORMAL);
    snprintf(buf, sizeof(buf), "STAT:0x%02X", status);
    OLED_PrintASCIIString(0,  8, buf, &afont8x6, OLED_COLOR_NORMAL);
    snprintf(buf, sizeof(buf), "FIFO:0x%02X", fifo);
    OLED_PrintASCIIString(0, 16, buf, &afont8x6, OLED_COLOR_NORMAL);

    /* 2. 试发一包，单模块预期 ret=2（MAX_RT，无对端应答） */
    NRF24L01_TxPacket[0] = 0xA5;
    NRF24L01_TxPacket[1] = 0x5A;
    uint8_t ret = NRF24L01_Send();
    snprintf(buf, sizeof(buf), "Send:%d", ret);
    OLED_PrintASCIIString(0, 24, buf, &afont8x6, OLED_COLOR_NORMAL);

    /* 3. 试收一包，单模块预期 ret=0（无数据） */
    uint8_t rcv = NRF24L01_Receive();
    snprintf(buf, sizeof(buf), "Recv:%d", rcv);
    OLED_PrintASCIIString(0, 32, buf, &afont8x6, OLED_COLOR_NORMAL);

    OLED_ShowFrame();

}

/* ======================= NRF24L01 收发测试 ======================= */

/**
 * @brief NRF24L01 按键发送/接收测试
 * @note  放在主循环 while(1) 中调用，按 KEY1 发送数据
 */
void Test_NRF24L01_WithKey(void)
{
    char buf[32];

    // ---------------------------------------------------
    // 1. 发送部分：检测 KEY_1 的【单击】事件
    // ---------------------------------------------------
    // 你的库在按下松开后，会触发一次 KEY_SINGLE 事件，查询一次后自动清除，不阻塞
    if (Key_Check(KEY_1, KEY_SINGLE))
    {
        // 每次按键，数据包内容累加
        NRF24L01_TxPacket[0]++;
        NRF24L01_TxPacket[1] += 2;
        NRF24L01_TxPacket[2] += 3;
        NRF24L01_TxPacket[3] += 4;

        // 发送数据
        uint8_t flag = NRF24L01_Send();

        // 在屏幕上打印发送的数据和状态
        OLED_NewFrame();
        sprintf(buf, "T:%02X %02X %02X %02X",
                NRF24L01_TxPacket[0], NRF24L01_TxPacket[1],
                NRF24L01_TxPacket[2], NRF24L01_TxPacket[3]);
        OLED_PrintString(0, 0, buf, &font16x16, OLED_COLOR_NORMAL);

        sprintf(buf, "TX Flag: %d", flag);
        OLED_PrintString(0, 16, buf, &font16x16, OLED_COLOR_NORMAL);
        OLED_ShowFrame();
    }

    // ---------------------------------------------------
    // 2. 接收部分：查询是否收到数据
    // ---------------------------------------------------
    if (NRF24L01_Receive() == 1)
    {
        // 在屏幕上打印接收的数据
        OLED_NewFrame();
        sprintf(buf, "R:%02X %02X %02X %02X",
                NRF24L01_RxPacket[0], NRF24L01_RxPacket[1],
                NRF24L01_RxPacket[2], NRF24L01_RxPacket[3]);
        OLED_PrintString(0, 32, buf, &font16x16, OLED_COLOR_NORMAL);
        OLED_ShowFrame();
    }
}

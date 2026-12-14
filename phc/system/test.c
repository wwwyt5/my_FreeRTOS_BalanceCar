#include "test.h"
#include "oled.h"
#include "font.h"
#include "key.h"
#include "tb6612.h"
#include "Encoder.h"
#include "MPU6050.h"
#include "timer.h"
#include "Serial.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app2.h"
#include "BlueSerial.h"
#include "NRF24L01.h"

/* ================= 配置区（改这里就能换默认模式/速度） ================= */
#define TEST_MODE_DEFAULT   TEST_MODE_MOTOR   /* 上电默认模式 */
#define TEST_MOTOR_SPEED    60                /* 点动速度 0~100 */
#define KEY_MODE_SWITCH     1                 /* 1=K3 单击切换模式 */

/* 串口测试的静态状态（只本函数用，外部看不到） */
static uint8_t  s_rx_last  = 0;
static uint32_t s_rx_cnt   = 0;
static uint32_t s_tx_cnt   = 0;

/* ================= 内部状态 ================= */
static TestMode s_mode = TEST_MODE_DEFAULT;
static char     s_buf[24];

static const char* const s_mode_names[TEST_MODE_COUNT] = {
    "MOT", "ENC", "MPU", "SYS"
};

/* MPU 数据缓存（避免每帧重新读） */
static int16_t s_ax, s_ay, s_az, s_gx, s_gy, s_gz;

uint8_t KeyNum;
char buf[32];

/* ================= 公开接口 ================= */
void Test_Init(void)
{
    s_mode = TEST_MODE_DEFAULT;
    TB6612_Coast(ALL);              /* 上电停电机 */
}

void Test_SetMode(TestMode mode)
{
    if (mode < TEST_MODE_COUNT) s_mode = mode;
}

TestMode Test_GetMode(void) { return s_mode; }

const char* Test_GetModeName(TestMode mode)
{
    return (mode < TEST_MODE_COUNT) ? s_mode_names[mode] : "?";
}

/* ================= K3 单击切模式 ================= */
static void handle_mode_switch(void)
{
#if KEY_MODE_SWITCH
    if (Key_Check(KEY_3, KEY_SINGLE))
    {
        s_mode = (TestMode)(s_mode + 1);
        if (s_mode >= TEST_MODE_COUNT) s_mode = TEST_MODE_MOTOR;
        TB6612_Coast(ALL);          /* 切模式时停电机，防误动 */
    }
#endif
}

/* ================= 各模式逻辑 ================= */
static void logic_motor(void)
{
    if (Key_GetLevel(KEY_1)) TB6612_Forward(ONLY_A, TEST_MOTOR_SPEED);
    else                     TB6612_Coast  (ONLY_A);
    if (Key_GetLevel(KEY_2)) TB6612_Forward(ONLY_B, TEST_MOTOR_SPEED);
    else                     TB6612_Coast  (ONLY_B);
    if (Key_GetLevel(KEY_4)) TB6612_Brake  (ALL);
}

static void logic_encoder(void)
{
    /* 编码器采样在 timer.c 的 50ms 回调里，这里也让点动可用，方便看实时 RPM */
    if (Key_GetLevel(KEY_1)) TB6612_Forward(ONLY_A, TEST_MOTOR_SPEED);
    else                     TB6612_Coast  (ONLY_A);
    if (Key_GetLevel(KEY_2)) TB6612_Forward(ONLY_B, TEST_MOTOR_SPEED);
    else                     TB6612_Coast  (ONLY_B);
    if (Key_GetLevel(KEY_4)) TB6612_Brake  (ALL);
}

static void logic_mpu(void)
{
    MPU6050_GetData(&s_ax, &s_ay, &s_az, &s_gx, &s_gy, &s_gz);
}

static void logic_system(void)
{
    /* 无额外动作 */
}

/* ================= 各模式显示 ================= */
static void disp_line(uint8_t y, const char *s)
{
    OLED_PrintString(0, y, (char*)s, &font16x16, OLED_COLOR_NORMAL);
}

/* 底行：模式 + tick，所有模式共用 */
static void disp_tick_line(void)
{
    sprintf(s_buf, "[%s] T:%lu", Test_GetModeName(s_mode),
            (unsigned long)Timer_GetTick());
    disp_line(48, s_buf);
}

static void disp_motor(void)
{
    sprintf(s_buf, "L:%s", Key_GetLevel(KEY_1) ? "RUN" : "STP");
    disp_line(0, s_buf);
    sprintf(s_buf, "R:%s", Key_GetLevel(KEY_2) ? "RUN" : "STP");
    OLED_PrintString(64, 0, s_buf, &font16x16, OLED_COLOR_NORMAL);

    sprintf(s_buf, "Spd:%d%%", TEST_MOTOR_SPEED);
    disp_line(16, s_buf);

    disp_line(32, "K1L K2R K4STP");
    disp_tick_line();
}

static void disp_encoder(void)
{
    sprintf(s_buf, "L%4dRPM", speedL_rpm);
    disp_line(0, s_buf);
    sprintf(s_buf, "R%4dRPM", speedR_rpm);
    OLED_PrintString(64, 0, s_buf, &font16x16, OLED_COLOR_NORMAL);

    sprintf(s_buf, "P%4d", encL_pulse);
    disp_line(16, s_buf);
    sprintf(s_buf, "P%4d", encR_pulse);
    OLED_PrintString(64, 16, s_buf, &font16x16, OLED_COLOR_NORMAL);

    disp_line(32, "K1/K2 jog");
    disp_tick_line();
}

static void disp_mpu(void)
{
    sprintf(s_buf, "X%5d x%5d", s_ax, s_gx);   disp_line(0,  s_buf);
    sprintf(s_buf, "Y%5d y%5d", s_ay, s_gy);   disp_line(16, s_buf);
    sprintf(s_buf, "Z%5d z%5d", s_az, s_gz);   disp_line(32, s_buf);
    disp_tick_line();
}

static void disp_system(void)
{
    uint32_t t = Timer_GetTick();
    sprintf(s_buf, "Tick:%lu", (unsigned long)t);           disp_line(0,  s_buf);
    sprintf(s_buf, "Sec:%lu", (unsigned long)(t / 1000U));  disp_line(16, s_buf);
    sprintf(s_buf, "L%d R%d", speedL_rpm, speedR_rpm);      disp_line(32, s_buf);
    disp_tick_line();
}

/* ================= 主入口 ================= */
void Test_Loop(void)
{
    handle_mode_switch();

    OLED_NewFrame();

    switch (s_mode)
    {
    case TEST_MODE_MOTOR:   logic_motor();   disp_motor();   break;
    case TEST_MODE_ENCODER: logic_encoder(); disp_encoder(); break;
    case TEST_MODE_MPU:     logic_mpu();     disp_mpu();     break;
    case TEST_MODE_SYSTEM:  logic_system();  disp_system();  break;
    default: break;
    }

    OLED_ShowFrame();
}

/**
 * @brief 串口收发测试（独立函数，直接调用）
 * @note  调用一次刷新一帧：读接收 → 处理按键 → 刷 OLED
 *        建议放在 main.c 的 while(1) 里，配合 HAL_Delay(50) 每 50ms 调一次
 */
void Test_Serial(void)
{
    char buf[24];

    /* ---------- 1. 接收：有数据就更新状态 ---------- */
    if (Serial_GetRxFlag())
    {
        s_rx_last = Serial_GetRxData();
        s_rx_cnt++;
    }

    /* ---------- 2. 发送：按键触发 ---------- */
    if (Key_Check(KEY_1, KEY_SINGLE))
    {
        Serial_Printf("Hello from STM32!\r\n");
        s_tx_cnt++;
    }
    if (Key_Check(KEY_2, KEY_SINGLE))
    {
        Serial_Printf("Spd L=%d R=%d T=%lu\r\n",
                      speedL_rpm, speedR_rpm,
                      (unsigned long)Timer_GetTick());
        s_tx_cnt++;
    }

    /* ---------- 3. 显示 ---------- */
    OLED_NewFrame();

    /* 第 1 行：最近收到的字节 */
    if (s_rx_last >= 0x20 && s_rx_last < 0x7F)
        sprintf(buf, "RX:'%c'", s_rx_last);
    else
        sprintf(buf, "RX:0x%02X", s_rx_last);
    OLED_PrintString(0, 0, buf, &font16x16, OLED_COLOR_NORMAL);

    /* 第 2 行：收发累计 */
    sprintf(buf, "R:%lu T:%lu",
            (unsigned long)s_rx_cnt, (unsigned long)s_tx_cnt);
    OLED_PrintString(0, 16, buf, &font16x16, OLED_COLOR_NORMAL);

    /* 第 3 行：操作提示 */
    OLED_PrintString(0, 32, "K1:Hi K2:Spd", &font16x16, OLED_COLOR_NORMAL);

    /* 第 4 行：tick */
    sprintf(buf, "T:%lu", (unsigned long)Timer_GetTick());
    OLED_PrintString(0, 48, buf, &font16x16, OLED_COLOR_NORMAL);

    OLED_ShowFrame();
}

void Test_BlueSerial(void)
{
    // 1. 检查是否收到完整的一帧数据
    if (BlueSerial_ReceiveFlag())
    {
        // 2. 解析数据，把字符串按分隔符（比如逗号）拆分成数组
        BlueSerial_Receive();

        // 3. 安全检查：确保数组里至少有一个元素（即指令类型）
        if (BlueSerial_StringArray[0][0] != '\0')
        {
            /* --- 指令解析：前进 --- */
            if (strcmp(BlueSerial_StringArray[0], "FWD") == 0)
            {
                // 安全检查：确保数组里有两个元素（指令 + 速度）
                if (BlueSerial_StringArray[1][0] != '\0')
                {
                    int speed = atoi(BlueSerial_StringArray[1]);

                    // 限幅：把速度限制在 0 ~ 100 之间（视你 TB6612 的 PWM 范围而定）
                    if (speed > 40) speed = 40;
                    if (speed < 0)   speed = 0;

                    TB6612_Forward(ALL, (uint8_t)speed);
                }
                else
                {
                    // 如果只发了 FWD 没发速度，给个默认值，或者忽略
                    // 建议给个默认慢速，防止突然窜出去
                    TB6612_Forward(ALL, 30);
                }
            }
            /* --- 指令解析：停止 --- */
            else if (strcmp(BlueSerial_StringArray[0], "STOP") == 0)
            {
                TB6612_Brake(ALL);
            }
            /* --- 指令解析：后退 (建议加上) --- */
            else if (strcmp(BlueSerial_StringArray[0], "BWD") == 0)
            {
                if (BlueSerial_StringArray[1][0] != '\0')
                {
                    int speed = atoi(BlueSerial_StringArray[1]);
                    if (speed > 100) speed = 100;
                    if (speed < 0)   speed = 0;
                    TB6612_Backward(ALL, (uint8_t)speed);
                }
            }
        }
    }
}

/**
 * @brief MPU6050 六轴原始数据实时显示
 * @note  每次调用读一次数据 + 刷一帧，放在 while(1) 里配合 HAL_Delay(50) 使用
 *        布局：左列加速度 AX/AY/AZ，右列陀螺仪 GX/GY/GZ
 */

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

void Receive_Joystick(void)
{
    static int8_t target_LH = 0, target_LV = 0;
    static int8_t target_RH = 0, target_RV = 0;
    static uint8_t KEY = 0;
    // 如果成功接收到数据包
    if (NRF24L01_Receive() == 1)
    {
        uint8_t ID = NRF24L01_RxPacket[0];
        if (ID == 0x00)
        {
            target_LH = (int8_t)NRF24L01_RxPacket[1];   // ← 不写 int8_t
            target_LV = (int8_t)NRF24L01_RxPacket[2];
            target_RH = (int8_t)NRF24L01_RxPacket[3];
            target_RV = (int8_t)NRF24L01_RxPacket[4];
            KEY       = NRF24L01_RxPacket[5];

            if (KEY == 1) RunFlag = 0;
            if (KEY == 2) RunFlag = 1;

            /* ★ 关键：映射到 PID 目标 */
            SpeedPID.Target = target_LV / 25.0f;
            TurnPID.Target  = target_RH / 25.0f;

        }
    }
}

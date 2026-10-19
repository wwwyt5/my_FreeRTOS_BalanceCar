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
    OLED_PrintString(0, y, s, &font16x16, OLED_COLOR_NORMAL);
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
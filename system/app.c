//
// Created by wyt161 on 2026/10/19.
// 应用层：MPU6050 校准 + 角度显示/串口波形
//
// 分工：
//   attitude.c        ：10ms 采样 + 互补滤波（只允许 timer.c 的中断调用）
//   app.c（本文件）    ：上电校准、OLED 显示、串口波形（只在主循环跑）
//

#include "app.h"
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

/* ======================= 可调参数 ======================= */
#define CALIB_DISCARD_SAMPLES   50      /* 丢弃上电初期不稳定数据 */
#define CALIB_SAMPLES           500     /* 正式采样次数，每次隔 2ms，约 1s */

#define DISPLAY_PERIOD_MS       100U    /* OLED 刷新周期 */
#define PLOT_PERIOD_MS          20U     /* 串口波形周期，50Hz */

/* ======================= pid参数 ======================= */

PID_t AnglePID = {
    .Kp = 3,
    .Ki = 0.1,
    .Kd = 3,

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
    .Kp = 4,						//比例项权重
    .Ki = 3,						//积分项权重
    .Kd = 0,						//微分项权重

    .OutMax = 50,					//输出限幅的最大值
    .OutMin = -50,					//输出限幅的最小值
};

static uint8_t s_tune_mode = 0;   // 0=遥控  1=调参
static uint8_t s_tune_item = 0;   // 0=SpKp 1=SpKi 2=TuKp 3=TuKi

/* =====================================================================
 * 蓝牙遥控档位
 * ---------------------------------------------------------------------
 * 摇杆推满(±100) 时对应的物理量：
 *   SPEED_LEVEL：目标速度（RPM），车跑多快 ( 30 ~ 50 )
 *   TURN_LEVEL ：目标转向角速度（deg/s），转多急 ( 30 ~ 60 )
 * ===================================================================== */
#define SPEED_LEVEL  50.0f    /* 满摇杆 = 50 RPM */
#define TURN_LEVEL   30.0f    /* 满摇杆 = 30 差速目标 */

/* ======================= 校准 ======================= */

/**
 * @brief 上电静态校准：陀螺零偏 + 机械中心角偏差
 * @note  调用条件：MPU6050_Init() 已完成、车体竖直且绝对静止、Timer_Init() 未启动。
 *        结果写入 attitude.c 里的 gyro_offset / AngleAcc_Offset（attitude.c 的滤波直接使用）。
 */
void MPU6050_AutoCalibrate(void)
{
    int16_t ax, ay, az, gx, gy, gz;
    int32_t sum_gy  = 0;
    float   sum_ang = 0.0f;
    int     i;

    /* 1) 丢掉上电初期不稳定的数据 */
    for (i = 0; i < CALIB_DISCARD_SAMPLES; i++)
    {
        MPU6050_GetData(&ax, &ay, &az, &gx, &gy, &gz);
        HAL_Delay(2);
    }

    /* 2) 采样求平均 */
    for (i = 0; i < CALIB_SAMPLES; i++)
    {
        MPU6050_GetData(&ax, &ay, &az, &gx, &gy, &gz);
        sum_gy  += gy;
        sum_ang += -atan2f((float)ax, (float)az) * 180.0f / 3.14159265f;
        HAL_Delay(2);
    }

    /* 3) 陀螺零偏：attitude.c 里用 gyro_rate = (gy - gyro_offset) */
    gyro_offset = (float)sum_gy / (float)CALIB_SAMPLES;

    /* 4) 机械中心角偏差：对应参考程序 AngleAcc_Offset = -AngleAcc_Ave，
     *    补偿后车体竖直静止时 AngleAcc_Cali ≈ 0 */
    AngleAcc_Offset = -sum_ang / (float)CALIB_SAMPLES;
}

/* ======================= 显示工具 ======================= */

/**
 * @brief 不依赖 %f 的角度格式化，最长 8 字符（font16x16：128/16 = 8 字符/行）
 *        例："C:+12.3"
 */
static void fmt_angle(char *buf, const char *tag, float v)
{
    char  sign;
    float a;
    int   ip;
    int   fp;

    sign = (v < 0.0f) ? '-' : '+';
    a    = fabsf(v);
    ip   = (int)a;
    fp   = (int)((a - (float)ip) * 10.0f + 0.5f);
    if (fp >= 10)
    {
        fp = 0;
        ip ++;
    }
    sprintf(buf, "%s%c%d.%d", tag, sign, ip, fp);
}


/* ======================= 角度显示 ======================= */

/**
 * @brief 角度显示（主循环调用，自带 100ms 限时，不阻塞控制）
 * @note  A = 中心校准后的加速度角，L = 一阶低通后的加速度角，
 *        G = 陀螺预测角（融合前），C = 互补滤波输出
 */
void Test_MPU_Display(void)
{
    static uint32_t last_time = 0;
    char buf[24];

    if (Timer_GetTick() - last_time < DISPLAY_PERIOD_MS)
    {
        return;
    }
    last_time = Timer_GetTick();

    OLED_NewFrame();
    fmt_angle(buf, "A:", AngleAcc_Cali);    OLED_PrintString(0,  0, buf, &font16x16, OLED_COLOR_NORMAL);
    fmt_angle(buf, "L:", AngleAcc_Filter);  OLED_PrintString(0, 16, buf, &font16x16, OLED_COLOR_NORMAL);
    fmt_angle(buf, "G:", AngleGyro);        OLED_PrintString(0, 32, buf, &font16x16, OLED_COLOR_NORMAL);
    fmt_angle(buf, "C:", Angle);            OLED_PrintString(0, 48, buf, &font16x16, OLED_COLOR_NORMAL);
    OLED_ShowFrame();
}

/* ============ 三角度显示：Angle / AngleGyro / AngleDelta ============ */
void Test_Angle_3Values(void)
{
    static uint32_t last_time = 0;
    char buf[24];

    if (Timer_GetTick() - last_time < DISPLAY_PERIOD_MS)   // 100ms
        return;
    last_time = Timer_GetTick();

    OLED_NewFrame();

    fmt_angle(buf, "C:", Angle);        // 互补融合输出
    OLED_PrintString(0, 0,  buf, &font16x16, OLED_COLOR_NORMAL);

    fmt_angle(buf, "G:", AngleGyro);    // 陀螺积分（未融合）
    OLED_PrintString(0, 16, buf, &font16x16, OLED_COLOR_NORMAL);

    /* AngleDelta 量级 0.0x°，用两位小数；1位小数会全是 0.0 */
    int32_t d100 = (int32_t)(AngleDelta * 100.0f);        // ×100 保留两位
    char sign = (d100 < 0) ? '-' : '+';
    int32_t a = (d100 < 0) ? -d100 : d100;
    sprintf(buf, "D:%c%d.%02d", sign, (int)(a / 100), (int)(a % 100));
    OLED_PrintString(0, 32, buf, &font16x16, OLED_COLOR_NORMAL);

    // 第 4 行随你：tick / 状态 / 留空
    // sprintf(buf, "T:%lu", (unsigned long)Timer_GetTick());
    // OLED_PrintString(0, 48, buf, &font16x16, OLED_COLOR_NORMAL);

    OLED_ShowFrame();
}

/* ============ 蓝牙：把三角度发给手机看波形 ============ */
void Test_Angle_BluePlot(void)
{
    static uint32_t last_time = 0;

    if (Timer_GetTick() - last_time < 50)   // 20Hz，波形足够顺
        return;
    last_time = Timer_GetTick();

    /* AngleDelta 比 Angle/AngleGyro 小 2 个数量级，单独 ×1000 放大，
       手机里把通道 3 的显示值 ÷1000 就是 °(增量) */
    BlueSerial_Printf("[plot,%d,%d,%d]\r\n",
                      (int)(Angle      * 100.0f),   // ch0 ÷100  = °
                      (int)(AngleGyro  * 100.0f),   // ch1 ÷100  = °
                      (int)(AngleDelta * 1000.0f)); // ch2 ÷1000 = °/10ms
}

/* ======================= 六轴原始数据 ======================= */

/**
 * @brief 六轴原始数据页（调试用）
 * @note  主循环直接读 MPU6050 会和 10ms 解算抢同一路软件 I2C，
 *        所以必须先 DebugFlag = 1 冻结解算（timer.c 中 DebugFlag 会跳过 Attitude_Update），
 *        退出时再把 DebugFlag 置回 0。
 */
void Test_MPU(void)
{
    int16_t ax, ay, az, gx, gy, gz;
    char buf[24];
    float acc;

    if (!DebugFlag)
    {
        OLED_NewFrame();
        OLED_PrintString(0,  0, "RAW MPU",  &font16x16, OLED_COLOR_NORMAL);
        OLED_PrintString(0, 16, "DBG=0",    &font16x16, OLED_COLOR_NORMAL);
        OLED_PrintString(0, 32, "SET FLAG", &font16x16, OLED_COLOR_NORMAL);
        OLED_ShowFrame();
        return;
    }

    MPU6050_GetData(&ax, &ay, &az, &gx, &gy, &gz);
    acc = -atan2f((float)ax, (float)az) * 180.0f / 3.14159265f;

    OLED_NewFrame();
    sprintf(buf, "AX%5d", ax);  OLED_PrintString(0,  0, buf, &font16x16, OLED_COLOR_NORMAL);
    sprintf(buf, "AY%5d", ay);  OLED_PrintString(64, 0, buf, &font16x16, OLED_COLOR_NORMAL);
    sprintf(buf, "AZ%5d", az);  OLED_PrintString(0, 16, buf, &font16x16, OLED_COLOR_NORMAL);
    sprintf(buf, "GX%5d", gx);  OLED_PrintString(64, 16, buf, &font16x16, OLED_COLOR_NORMAL);
    sprintf(buf, "GY%5d", gy);  OLED_PrintString(0, 32, buf, &font16x16, OLED_COLOR_NORMAL);
    sprintf(buf, "GZ%5d", gz);  OLED_PrintString(64, 32, buf, &font16x16, OLED_COLOR_NORMAL);

    fmt_angle(buf, "Ac", acc);
    OLED_PrintString(0, 48, buf, &font16x16, OLED_COLOR_NORMAL);
    OLED_ShowFrame();
}

/* ======================= 串口波形 ======================= */

/**
 * @brief 串口波形（VOFA+ FireWater 协议），主循环调用，自带 20ms 限时
 * @note  发送值 = 角度 × 100；VOFA+ 里把 4 个通道都除以 100 即得 °
 *        通道顺序：0=加速度角(校准后) 1=低通后加速度角 2=陀螺预测角 3=互补输出
 */
void Test_Angle_Plot(void)
{
    static uint32_t last_time = 0;

    if (Timer_GetTick() - last_time < PLOT_PERIOD_MS)
    {
        return;
    }
    last_time = Timer_GetTick();

    Serial_Printf("[plot,%d,%d,%d,%d]\r\n",
                  (int)(AngleAcc_Cali   * 100.0f),
                  (int)(AngleAcc_Filter * 100.0f),
                  (int)(AngleGyro       * 100.0f),
                  (int)(Angle           * 100.0f));
}

/* =====================================================================
 * 蓝牙串口处理
 * ---------------------------------------------------------------------
 * 数据来源：手机 App → HC-05/06 → USART2 → BlueSerial 库
 * 调用位置：主循环 while(1) 里每次循环调一次，非阻塞
 *
 * 协议格式（FireWater 风格，一包一组方括号，逗号分隔）：
 *   摇杆包：[joystick,LH,LV,RH,RV]
 *            LH = 左摇杆横向  LV = 左摇杆纵向
 *            RH = 右摇杆横向  RV = 右摇杆纵向
 *            值域 -100 ~ +100，0 表示回中
 *
 *   按键包：[key,编号,down/up]
 *            编号 = 1/2/3，对应车上 K1/K2/K3
 *            down = 按下瞬间  up = 松开瞬间
 *
 * 设计思路：
 *   1) 摇杆 → 直接写 SpeedPID/TurnPID 的 Target（PID 跑在 50ms 中断里）
 *   2) 按键 → 转成 Key_Trigger() 注入事件，主循环像读物理按键一样读它
 *      好处：蓝牙按键和物理按键完全走同一套状态机，不用写两份逻辑
 * ===================================================================== */
void App_BlueSerialProcess(void)
{
    if (!BlueSerial_ReceiveFlag())
        return;

    BlueSerial_Receive();

    /* ---- 摇杆包：[joystick,LH,LV,RH,RV] ---- */
    if (strcmp(BlueSerial_StringArray[0], "joystick") == 0)
    {
        int16_t LV = (int16_t)atoi(BlueSerial_StringArray[2]);   /* 左摇杆纵向 */
        int16_t RH = (int16_t)atoi(BlueSerial_StringArray[3]);   /* 右摇杆横向 */

        SpeedPID.Target = LV / 25.0f;    // ±4 RPS
        TurnPID.Target  = RH / 25.0f;    // ±4 RPS 差速

        // 参数直接用参考代码的
        SpeedPID.Kp = 2.0f;  SpeedPID.Ki = 0.05f;  SpeedPID.Kd = 0;
        SpeedPID.OutMax = 20.0f;  SpeedPID.OutMin = -20.0f;

        TurnPID.Kp = 4.0f;   TurnPID.Ki = 3.0f;   TurnPID.Kd = 0;
        TurnPID.OutMax = 50.0f;  TurnPID.OutMin = -50.0f;

    }
    /* ---- 按键包：[key,1,up] ---- */
    else if (strcmp(BlueSerial_StringArray[0], "key") == 0)
    {
        if (strcmp(BlueSerial_StringArray[1], "1") == 0 &&
            strcmp(BlueSerial_StringArray[2], "up") == 0)
        {
            Key_Trigger(KEY_1, KEY_SINGLE);   /* ← 用 Key_Trigger，不用 Key_Flag */
        }
        else if (strcmp(BlueSerial_StringArray[1], "2") == 0 &&
                 strcmp(BlueSerial_StringArray[2], "up") == 0)
        {
            Key_Trigger(KEY_2, KEY_SINGLE);
        }
        else if (strcmp(BlueSerial_StringArray[1], "3") == 0 &&
                 strcmp(BlueSerial_StringArray[2], "up") == 0)
        {
            Key_Trigger(KEY_3, KEY_SINGLE);
        }
    }
}

/* ======================= NRF24L01 硬件测试 ======================= */

/**
 * @brief NRF24L01 模块测试程序
 * @note  主循环调用，500ms刷新一次，不会阻塞控制
 */
void Test_NRF24L01(void)
{
    static uint32_t last_time = 0;
    if (Timer_GetTick() - last_time < 500) return; // 500ms 测一次
    last_time = Timer_GetTick();

    uint8_t read_val;
    char buf[32];

    OLED_NewFrame();
    OLED_PrintString(0, 0, "NRF24L01 TEST", &font16x16, OLED_COLOR_NORMAL);

    // =========================================================
    // 测试 1：SPI 读写测试 (检查接线和模块好坏)
    // 原理：向 RF 通道寄存器写入 0x40 (64通道)，再读出来看是否一致
    // =========================================================
    NRF24L01_WriteReg(NRF24L01_RF_CH, 0x40);
    read_val = NRF24L01_ReadReg(NRF24L01_RF_CH);

    if (read_val == 0x40) {
        OLED_PrintString(0, 16, "SPI: OK", &font16x16, OLED_COLOR_NORMAL);
        Serial_Printf("[NRF] SPI OK\r\n");
    } else {
        // 如果读出来是 0x00 或 0xFF，说明完全没通 (检查线有没有插反、CSN/SCK/MOSI/MISO 引脚配错)
        sprintf(buf, "SPI: ERR(%02X)", read_val);
        OLED_PrintString(0, 16, buf, &font16x16, OLED_COLOR_NORMAL);
        Serial_Printf("[NRF] SPI FAIL, read: %02X\r\n", read_val);
        OLED_ShowFrame();
        return; // 通信都没通，就不测发送了
    }

    // 测试完后，恢复原本的通道 (0x02)
    NRF24L01_WriteReg(NRF24L01_RF_CH, 0x02);

    // =========================================================
    // 测试 2：发送测试 (检查射频部分好坏)
    // =========================================================
    NRF24L01_TxPacket[0] = 0x55; // 随便塞点数据
    uint8_t send_flag = NRF24L01_Send();

    if (send_flag == 1) {
        OLED_PrintString(0, 32, "TX: OK (ACK)", &font16x16, OLED_COLOR_NORMAL);
        Serial_Printf("[NRF] TX OK (Received ACK)\r\n");
    } else if (send_flag == 2) {
        // 没有接收端时，一直发不出去会返回 2，这其实是好消息，说明模块在工作！
        OLED_PrintString(0, 32, "TX: OK (No ACK)", &font16x16, OLED_COLOR_NORMAL);
        Serial_Printf("[NRF] TX OK (No ACK, normal if no RX)\r\n");
    } else {
        // 返回 3 或 4，说明模块存在问题
        sprintf(buf, "TX: FAIL(%d)", send_flag);
        OLED_PrintString(0, 32, buf, &font16x16, OLED_COLOR_NORMAL);
        Serial_Printf("[NRF] TX FAIL, flag: %d\r\n", send_flag);
    }

    OLED_ShowFrame();
}

void App_HandleTune(int8_t lv, uint8_t key)
{
    switch (key) {
    case 3: s_tune_item = (s_tune_item + 1) % 4; break;
    case 4: s_tune_mode ^= 1; break;
    }

    if (s_tune_mode) {
        float d = lv / 1000.0f;   // 每帧最多 ±0.1
        switch (s_tune_item) {
        case 0: SpeedPID.Kp = fmaxf(0, SpeedPID.Kp + d); break;
        case 1: SpeedPID.Ki = fmaxf(0, SpeedPID.Ki + d*0.1f); break;
        case 2: TurnPID.Kp  = fmaxf(0, TurnPID.Kp  + d); break;
        case 3: TurnPID.Ki  = fmaxf(0, TurnPID.Ki  + d*0.1f); break;
        }
    }
}

void Test_PID_Monitor(void)
{
    static uint32_t last = 0;
    if (Timer_GetTick() - last < 100) return;
    last = Timer_GetTick();

    OLED_NewFrame();
    char buf[24];

    /* 第1行：角度 + 角度环目标 */
    snprintf(buf, sizeof(buf), "A:%+5.1f T:%+5.1f", Angle, AnglePID.Target);
    OLED_PrintASCIIString(0, 0, buf, &afont8x6, OLED_COLOR_NORMAL);

    /* 第2行：平均PWM + 差速PWM */
    snprintf(buf, sizeof(buf), "P:%+4d D:%+4d", AvePWM, DifPWM);
    OLED_PrintASCIIString(0, 12, buf, &afont8x6, OLED_COLOR_NORMAL);

    /* 第3行：实际速度 + 目标速度（★ 前进/后退调参关键） */
    snprintf(buf, sizeof(buf), "V:%+4.2f T:%+4.2f", AveSpeed, SpeedPID.Target);
    OLED_PrintASCIIString(0, 24, buf, &afont8x6, OLED_COLOR_NORMAL);

    /* 第4行：差速实际 + 转向目标（★ 转弯调参关键） */
    snprintf(buf, sizeof(buf), "S:%+4.2f T:%+4.2f", DifSpeed, TurnPID.Target);
    OLED_PrintASCIIString(0, 36, buf, &afont8x6, OLED_COLOR_NORMAL);

    /* 第5行：运行状态 */
    snprintf(buf, sizeof(buf), "Run:%d", RunFlag);
    OLED_PrintASCIIString(0, 48, buf, &afont8x6, OLED_COLOR_NORMAL);

    OLED_ShowFrame();
}

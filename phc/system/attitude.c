#include "attitude.h"
#include "MPU6050.h"
#include "Encoder.h"
#include <math.h>

float AngleAcc_Offset = 0.0f;
float gyro_offset     = 0.0f;
volatile float AngleAcc, AngleAcc_Cali, AngleAcc_Filter;
volatile float AngleDelta, AngleGyro, Angle;

static uint8_t s_accFilterInited = 0;

void Attitude_Init(void)
{
    AngleAcc = AngleAcc_Cali = AngleAcc_Filter = 0.0f;
    AngleDelta = AngleGyro = Angle = 0.0f;
    s_accFilterInited = 0;
}

void Attitude_Reset(void)          /* 对应参考 main.c:144 */
{
    Angle = AngleAcc_Filter;
}

void Attitude_Update(void)          /* 对应参考 main.c:306–333，10ms 一次 */
{
    int16_t ax, ay, az, gx, gy, gz;
    MPU6050_GetData(&ax, &ay, &az, &gx, &gy, &gz);

    /* 1) 加速度计俯仰角；负号沿用你 timer.c:83 的约定，全项目统一 */
    AngleAcc = -atan2f((float)ax, (float)az) * 180.0f / 3.14159265f;

    /* 2) 陀螺零偏修正 → deg/s；用 float，别用 int16 做加法（参考的隐患） */
    float gyro_rate = ((float)gy - gyro_offset) / 32768.0f * 2000.0f;

    /* 3) 机械中心角校准 */
    AngleAcc_Cali = AngleAcc + AngleAcc_Offset;

    /* 4) 加速度角一阶低通（Alpha0=0.8）；首拍用当前值，避免从 0 爬升 */
    if (!s_accFilterInited) { AngleAcc_Filter = AngleAcc_Cali; s_accFilterInited = 1; }
    AngleAcc_Filter = ATTITUDE_ALPHA0 * AngleAcc_Filter
                    + (1.0f - ATTITUDE_ALPHA0) * AngleAcc_Cali;

    /* 5) 陀螺积分 */
    AngleDelta = gyro_rate * ATTITUDE_DT;
    Angle     += AngleDelta;           /* 对应参考 main.c:328 */
    AngleGyro  = Angle;                /* 只给显示/波形看，不参与融合 */

    /* 6) 动态互补系数：差速越大越信陀螺（注意转/秒单位换算） */
    float dif_rps = ((float)speedL_rpm - (float)speedR_rpm) / 60.0f;
    float alpha1  = fabsf(dif_rps) / 5.0f * 0.02f + ATTITUDE_ALPHA1_MIN;
    if (alpha1 > ATTITUDE_ALPHA1_MAX) alpha1 = ATTITUDE_ALPHA1_MAX;

    /* 7) 互补融合 */
    Angle = alpha1 * AngleAcc_Filter + (1.0f - alpha1) * Angle;
}
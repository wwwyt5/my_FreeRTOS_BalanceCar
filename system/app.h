//
// Created by wyt161 on 2026/10/19.
// 应用层：MPU6050 校准 + 角度显示/串口波形
// 说明：姿态解算本身在 attitude.c，本文件只负责“校准 + 看数据”。
//

#ifndef PHC_APP_H
#define PHC_APP_H

#include "main.h"
#include "attitude.h"   /* Angle / AngleAcc_Cali / AngleAcc_Filter / AngleGyro / gyro_offset / AngleAcc_Offset */
#include "pid.h"


/* 上电静态校准：陀螺零偏 + 机械中心角偏差（阻塞约 1.1s）
 * 调用条件：MPU6050_Init() 之后、Timer_Init() 之前；车体竖直且绝对静止 */
void MPU6050_AutoCalibrate(void);

/* 角度显示：主循环调用，内部 100ms 限时
 * 行序：A=中心校准后加速度角  L=低通后加速度角  G=陀螺预测角  C=互补滤波输出 */
void Test_MPU_Display(void);
void Test_Angle_3Values(void);
void Test_Angle_BluePlot(void);

/* 六轴原始数据页：调试用，主循环调用
 * 注意：进入前必须 DebugFlag = 1（冻结 10ms 解算，避免主循环和中断抢软件 I2C），退出时置回 0 */
void Test_MPU(void);

/* 串口波形（VOFA+ FireWater 协议）：主循环调用，内部 20ms 限时，4 通道 ×100 */
void Test_Angle_Plot(void);
void Test_NRF24L01(void);
void App_BlueSerialProcess(void);

void Test_PID_Monitor(void);

#endif //PHC_APP_H
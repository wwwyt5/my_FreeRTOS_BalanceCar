//
// Created by wyt161 on 2026/11/3.
//

#ifndef REMOTE_TASK_MAIN_H
#define REMOTE_TASK_MAIN_H

#include "FreeRTOS.h"
#include "main.h"
#include "cmsis_os2.h"
#include <stdint.h>

extern osSemaphoreId_t RecvSemHandle;
extern osMutexId_t OLEDMutexHandle;
extern osMessageQueueId_t QueueKeyHandle;

extern float display_kp, display_ki, display_kd;
extern uint8_t KeyNum;
extern int16_t AD_LH, AD_LV, AD_RH, AD_RV;
extern int8_t LH, LV, RH, RV;

extern uint8_t EditMode;       // 0=驾驶, 1=调参
extern uint8_t CurrPID;        // 0=Angle, 1=Speed, 2=Turn
extern uint8_t CurrParam;      // 0=Kp, 1=Ki, 2=Kd
extern uint8_t IsLocked;       // 0=未锁定(可切换), 1=锁定(可加减)
extern float StepSize;     // 默认步长
extern uint8_t KEY;

void StartRecvTask(void *argument);
void StartCtrlTask(void *argument);
void StartKeyTask(void *argument);
void StartADCTask(void *argument);
void StartDisplayTask(void *argument);

#endif //REMOTE_TASK_MAIN_H

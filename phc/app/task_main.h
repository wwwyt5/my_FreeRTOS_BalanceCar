#ifndef APP_TASKS_H
#define APP_TASKS_H

#include "cmsis_os2.h"
#include "stdint.h"
#include "pid.h"
#include "timer.h"      /* RunFlag / Angle / AngleRaw / g_ctrl / PWM 全局量 */

/* ==================== CubeMX 生成的句柄 (freertos.c) ==================== */
extern osThreadId_t ControlTaskHandle;
extern osThreadId_t SpeedTaskHandle;
extern osThreadId_t CommTaskHandle;
extern osThreadId_t DisplayTaskHandle;
extern osThreadId_t KeyTaskHandle;

extern osMessageQueueId_t QueueRemoteHandle;
extern osMutexId_t MutexPIDHandle;
extern osSemaphoreId_t SemControlHandle;

/* ==================== PID 实例 (app2.c) ==================== */
extern PID_t AnglePID;
extern PID_t SpeedPID;
extern PID_t TurnPID;

/* ==================== 控制参数 ==================== */
#define CTRL_LOOP_PERIOD_MS         10U     /* 直立环周期 10ms = 100Hz */
#define CTRL_MAX_TILT_DEG           45.0f   /* 运行中倾角超过此值立即停机 */
#define CTRL_START_MAX_TILT_DEG     30.0f   /* 启动时倾角必须小于此值 */
#define SPEED_LOOP_PERIOD_MS        50U     /* 速度环周期 50ms = 20Hz（与编码器换算常数 1200 对应） */

/* 统一的启停入口：物理按键 K1 和 VOFA+ 命令都走这里，保证逻辑一致
 * on != 0：先检查倾角、清 PID 状态，再启动；on == 0：立即停机 */
void App_RequestRun(uint8_t on);

/* NRF24L01 手柄链路状态（app/task_remote.c 维护，1 = 在线） */
extern volatile uint8_t Remote_Link;

#endif // APP_TASKS_H

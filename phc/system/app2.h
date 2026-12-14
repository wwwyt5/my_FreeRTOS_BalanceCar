//
// Created by wyt161 on 2026/10/26.
//

#ifndef PHC_APP2_H
#define PHC_APP2_H
#include "pid.h"

/* PID 实例（定义在 app.c） */
extern PID_t AnglePID;    /* 直立环 */
extern PID_t SpeedPID;
extern PID_t TurnPID;
extern int8_t g_LH, g_LV, g_RH, g_RV, g_KEY;

void Angle_Test(void);
void Key_set(void);
void Joystick_Set(void);
void Test_joy(void);
void Remote_Update(void);
void Angle_Test_2(void);

#endif //PHC_APP2_H

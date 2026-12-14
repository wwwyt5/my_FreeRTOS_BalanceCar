#include "task_main.h"
#include "MPU6050.h"
#include "tb6612.h"
#include <math.h>

/* ============================================================================
 * 直立环 + 转向环控制任务（100Hz）
 * ----------------------------------------------------------------------------
 *   MPU6050 六轴 -> 互补滤波 -> AngleRaw -> 减机械零位 -> Angle
 *   AnglePID(直立) -> 基础 PWM
 *   + 转向环：陀螺 Z 轴 YawRate -> TurnPID -> 左右轮差速 -> 左右 PWM
 *   左右 PWM -> TB6612
 *
 * ★ 和其它任务的共享方式：
 *   读：g_ctrl (VOFA+ 命令写的参数)、RunFlag (按键/命令写的启停)
 *   写：AngleRaw / Angle / YawRate / AvePWM / LeftPWM / RightPWM，
 *       都是 32 位单次读写，不加锁也不会撕裂；彻底避开优先级反转。
 *
 * ★ 启停逻辑：
 *   - K1（App_RequestRun）= 一键开/关 直立环 + 速度环
 *   - 转向环默认关闭，只能用命令 turn=1 打开（按你的要求）
 * ==========================================================================*/

/* 启动/停止统一入口：按键 K1 和 VOFA+ 命令都走这里，保证行为一致 */
void App_RequestRun(uint8_t on)
{
    if (on != 0U)
    {
        /* 已经在运行就直接返回：避免上位机重复发 run=1 时在 comm 任务里
         * PID_Init 和控制任务的 PID_Update 并发改写同一个 PID_t */
        if (RunFlag != 0U)
        {
            return;
        }
        /* 车躺着/大倾角时拒绝启动：否则一使能就是满占空比冲出去 */
        if (fabsf(Angle) > CTRL_START_MAX_TILT_DEG)
        {
            RunFlag = 0U;
            return;
        }

        PID_Init(&AnglePID);   /* 清误差 / 积分 / 输出，避免上次残留 */
        /* 把"上次实际值"对齐到当前角度：否则使能瞬间 D 项会按 (Angle-0) 打一个
         * 很大的起始冲击，车会先猛冲一下 */
        AnglePID.Actual  = Angle;
        AnglePID.Actual1 = Angle;

        if (g_ctrl.TurnEnable != 0U)
        {
            PID_Init(&TurnPID);     /* 转向环积分清零 */
        }

        /* ★ K1 一键同时开直立环 + 速度环（速度环不再需要单独发 speed=1） */
        g_ctrl.SpdEnable = 1U;

        RunFlag = 1U;
    }
    else
    {
        RunFlag = 0U;
    }
}

void StartControlTask(void *argument)
{
    uint32_t tick;
    uint32_t now;
    int16_t  ax, ay, az, gx, gy, gz;
    float    acc_angle;
    float    gyro_rate;
    float    raw;
    int16_t  pwm;
    int16_t  dif;
    float    turn;
    uint8_t  turnOn;

    (void)argument;

    /* 上电默认限幅（app2.c 里的结构体只给了 Kp/Ki/Kd，这里补齐） */
    AnglePID.OutMax    = 100.0f;
    AnglePID.OutMin    = -100.0f;
    AnglePID.OutOffset = g_ctrl.DeadZone;
    AnglePID.Target    = g_ctrl.Target;

    TurnPID.OutOffset  = 0.0f;
    TurnPID.OutMax     = g_ctrl.TurnOutMax;
    TurnPID.OutMin     = -g_ctrl.TurnOutMax;

    tick = osKernelGetTickCount();

    for (;;)
    {
        /* 1) 读六轴原始数据（软件 I2C，约 1ms） */
        MPU6050_GetData(&ax, &ay, &az, &gx, &gy, &gz);

        /* 原始值也给出去（gyrozero 命令要用到当前 GZ 做零偏标定） */
        AX = ax; AY = ay; AZ = az;
        GX = gx; GY = gy; GZ = gz;

        /* 2) 互补滤波：老代码一致，把写死的 -1.3° 换成可标定的 ZeroOffset */
        acc_angle = -atan2f((float)ax, (float)az) * 57.29578f;
        gyro_rate = ((float)gy - 3.0f) / 32768.0f * 2000.0f;

        AngleAcc  = acc_angle;
        AngleGyro = gyro_rate;

        raw      = 0.01f * acc_angle + 0.99f * (AngleRaw + gyro_rate * 0.01f);
        AngleRaw = raw;
        Angle    = raw - g_ctrl.ZeroOffset;

        /* 3) 偏航角速度（°/s）：陀螺 Z 轴，减掉零偏后给转向环用 */
        YawRate = ((float)gz - g_ctrl.GzBias) * (2000.0f / 32768.0f);

        /* 4) 安全保护：倾角过大立即停机（摔车后别让电机继续狂转） */
        if ((Angle > CTRL_MAX_TILT_DEG) || (Angle < -CTRL_MAX_TILT_DEG))
        {
            RunFlag = 0U;
        }

        /* 5) 直立环 + 转向环 */
        if (RunFlag != 0U)
        {
            /* --- 直立环 --- */
            AnglePID.Kp        = g_ctrl.Kp;
            AnglePID.Ki        = g_ctrl.Ki;
            AnglePID.Kd        = g_ctrl.Kd;
            AnglePID.OutOffset = g_ctrl.DeadZone;
            AnglePID.Target    = g_ctrl.Target;
            AnglePID.Actual    = Angle;

            PID_Update(&AnglePID);

            pwm = (int16_t)(-AnglePID.Out);
            if (pwm > 100)       { pwm = 100; }
            else if (pwm < -100) { pwm = -100; }

            /* --- 转向环（默认关闭，turn=1 打开；反馈=偏航角速度） --- */
            turnOn = (uint8_t)((g_ctrl.TurnEnable != 0U) ? 1U : 0U);
            if (turnOn != 0U)
            {
                TurnPID.Kp        = g_ctrl.TurnKp;
                TurnPID.Ki        = g_ctrl.TurnKi;
                TurnPID.Kd        = g_ctrl.TurnKd;
                TurnPID.OutOffset = 0.0f;
                TurnPID.OutMax    = g_ctrl.TurnOutMax;
                TurnPID.OutMin    = -g_ctrl.TurnOutMax;
                TurnPID.Target    = g_ctrl.TurnTarget;
                TurnPID.Actual    = YawRate;

                PID_Update(&TurnPID);

                turn = TurnPID.Out * g_ctrl.TurnSign;
                if (turn > g_ctrl.TurnOutMax)       { turn = g_ctrl.TurnOutMax; }
                else if (turn < -g_ctrl.TurnOutMax) { turn = -g_ctrl.TurnOutMax; }
                dif = (int16_t)turn;
            }
            else
            {
                TurnPID.Out = 0.0f;
                dif = 0;
            }

            /* --- 合成左右 PWM：直立环给平均量，转向环给差分量 --- */
            AvePWM   = pwm;
            DifPWM   = dif;
            LeftPWM  = (int16_t)(pwm + (dif / 2));
            RightPWM = (int16_t)(pwm - (dif / 2));
            if (LeftPWM > 100)        { LeftPWM = 100; }
            else if (LeftPWM < -100)  { LeftPWM = -100; }
            if (RightPWM > 100)       { RightPWM = 100; }
            else if (RightPWM < -100) { RightPWM = -100; }

            TB6612_SetSpeedLR(LeftPWM, RightPWM);
        }
        else
        {
            AvePWM   = 0;
            DifPWM   = 0;
            LeftPWM  = 0;
            RightPWM = 0;
            TurnPID.Out = 0.0f;
            TB6612_Coast(ALL);
        }

        /* 6) 严格 10ms 周期 */
        tick += CTRL_LOOP_PERIOD_MS;
        now = osKernelGetTickCount();
        if ((int32_t)(now - tick) >= 0)
        {
            tick = now + CTRL_LOOP_PERIOD_MS;
        }
        (void)osDelayUntil(tick);
    }
}

#include "task_main.h"
#include "Encoder.h"

/* ============================================================================
 * 速度环（外环，20Hz / 50ms）
 * ----------------------------------------------------------------------------
 * 串级结构：
 *   速度环：目标速度(默认 0 RPS) - 实测平均速度 -> PID -> 目标倾斜角 g_ctrl.Target
 *   直立环：目标倾斜角 g_ctrl.Target - 实测角度   -> PID -> PWM（100Hz，另一个任务）
 *
 * ★ 50ms 必须和 Encoder_UpdateSpeed() 里的 1200(=60/0.05) 对应，改周期要一起改。
 * ★ 速度环只在 RunFlag=1 且 g_ctrl.SpdEnable=1 时接管 Target；
 *   关闭时把 Target 拉回 0，手动 target 命令照常可用。
 * ★ 编码器方向：手推车朝"正 PWM 方向"移动时，速度应为正；
 *   某个轮子反了就发 lsign=-1 / rsign=-1（或 esign=-1 同时翻）。
 * ★ 目标速度做了斜率限制（SPD_TARGET_SLEW_PER_CYCLE）：
 *   手柄松开时目标速度是斜坡回到 0，不会瞬间要求"满力刹车"，
 *   避免停车时前后点头/抖动。
 * ==========================================================================*/

/* 每个 50ms 周期目标速度最多变化多少 RPS（0.2/50ms = 4 RPS/s） */
#define SPD_TARGET_SLEW_PER_CYCLE   0.2f

void StartSpeedTask(void *argument)
{
    uint32_t tick;
    uint32_t now;
    uint8_t  wasActive = 0U;
    float    left;
    float    right;
    float    spdTarget = 0.0f;     /* 经过斜率限制后的目标速度 */

    (void)argument;

    SpeedPID.OutOffset = 0.0f;      /* 速度环不需要死区补偿 */
    SpeedPID.OutMax    = g_ctrl.SpdOutMax;
    SpeedPID.OutMin    = -g_ctrl.SpdOutMax;
    SpeedPID.Target    = g_ctrl.SpdTarget;

    tick = osKernelGetTickCount();

    for (;;)
    {
        /* 1) 编码器采样 + 换算（内部会把 TIM3/TIM4 计数器清零） */
        Encoder_UpdateSpeed();

        left  = ((float)speedL_rpm / 60.0f) * g_ctrl.EncSignL;   /* RPM -> RPS */
        right = ((float)speedR_rpm / 60.0f) * g_ctrl.EncSignR;

        LeftSpeed  = left;
        RightSpeed = right;
        AveSpeed   = (left + right) * 0.5f;
        DifSpeed   = (left - right) * 0.5f;

        /* 2) 速度环使能条件：直立环在跑 + 速度环开关打开 */
        if ((RunFlag != 0U) && (g_ctrl.SpdEnable != 0U))
        {
            if (wasActive == 0U)
            {
                PID_Init(&SpeedPID);    /* 进入速度环，清积分/输出 */
                spdTarget = 0.0f;       /* 目标速度从 0 开始爬坡 */
                wasActive = 1U;
            }

            /* 目标速度斜率限制：松开摇杆时不会瞬间从 4RPS 要求 0，
             * 而是 4RPS/s 平滑回落，避免"硬刹车"造成停车前后抖动 */
            {
                float cmd = g_ctrl.SpdTarget;
                float d   = cmd - spdTarget;
                if (d > SPD_TARGET_SLEW_PER_CYCLE)       { d = SPD_TARGET_SLEW_PER_CYCLE; }
                else if (d < -SPD_TARGET_SLEW_PER_CYCLE) { d = -SPD_TARGET_SLEW_PER_CYCLE; }
                spdTarget += d;
            }

            SpeedPID.Kp        = g_ctrl.SpdKp;
            SpeedPID.Ki        = g_ctrl.SpdKi;
            SpeedPID.Kd        = g_ctrl.SpdKd;
            SpeedPID.OutMax    = g_ctrl.SpdOutMax;
            SpeedPID.OutMin    = -g_ctrl.SpdOutMax;
            SpeedPID.OutOffset = 0.0f;
            SpeedPID.Target    = spdTarget;
            SpeedPID.Actual    = AveSpeed;

            PID_Update(&SpeedPID);

            /* 速度环输出直接作为直立环的目标角度：
             * 车往前跑(AveSpeed>0) -> 输出为负 -> 目标角后仰 -> 减速 */
            g_ctrl.Target = SpeedPID.Out;
        }
        else
        {
            if (wasActive != 0U)
            {
                wasActive = 0U;
                spdTarget = 0.0f;
                PID_Init(&SpeedPID);
                SpeedPID.Out = 0.0f;
                g_ctrl.Target = 0.0f;   /* 退出速度环：目标角回直立 */
            }
        }

        /* 3) 严格 50ms 周期 */
        tick += SPEED_LOOP_PERIOD_MS;
        now = osKernelGetTickCount();
        if ((int32_t)(now - tick) >= 0)
        {
            tick = now + SPEED_LOOP_PERIOD_MS;
        }
        (void)osDelayUntil(tick);
    }
}

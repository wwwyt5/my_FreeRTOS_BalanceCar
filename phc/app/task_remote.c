#include "task_main.h"
#include "NRF24L01.h"

/* ============================================================================
 * NRF24L01 手柄遥控任务（10ms）
 * ----------------------------------------------------------------------------
 * 手柄端代码：D:\owork\remote\App\task_ctrl.c，发包格式（32 字节）：
 *   RxPacket[0] = 0x00  帧头
 *   RxPacket[1] = LV    左摇杆上下（-101~+101） -> 目标速度
 *   RxPacket[2] = RH    右摇杆左右（-101~+101） -> 目标偏航角速度
 *   RxPacket[5] = KEY   1 = 按下启停键（一次性事件，手柄发完即清）
 *   RxPacket[6] = EditMode  0=驾驶 1=调参
 *   RxPacket[7] = (CurrPID<<4)|CurrParam
 *                 CurrPID: 0=角度环 1=速度环 2=转向环
 *                 CurrParam: 0=Kp 1=Ki 2=Kd
 *   RxPacket[8] = adjust  每次按键累计的调整量（±1）
 *   RxPacket[9] = step    0=0.01 1=0.1
 *
 * 车 -> 手柄回传（手柄 task_recv.c 期望）：
 *   TxPacket[0]=0xAA, [1..2]=Kp*100, [3..4]=Ki*100, [5..6]=Kd*100（大端）
 *
 * ★ 安全：300ms 收不到手柄数据 -> 目标速度/转向清零并停机。
 * ★ 转向环：收到手柄数据后自动打开；K1/手柄启停键都能一键开"直立环+速度环"。
 * ==========================================================================*/

#define REMOTE_PERIOD_MS        10U
#define REMOTE_TIMEOUT_MS       300U
#define REMOTE_TELEM_MS         100U

/* 摇杆量纲：手柄输出 -101~+101 */
#define REMOTE_SPEED_PER_UNIT   (1.0f / 25.0f)  /* ±101 -> ±4 RPS（约 ±4 转/秒） */
#define REMOTE_TURN_PER_UNIT    (-1.5f)         /* ±101 -> ±151 °/s（实测左右相反，取负修正） */

static uint32_t s_lastRxMs    = 0U;
static uint32_t s_lastTelemMs = 0U;
static uint8_t  s_link        = 0U;

/* 给 OLED 显示用：1 = 最近 300ms 内收到过手柄数据 */
volatile uint8_t Remote_Link = 0U;

static float Remote_AddClamp(float v, float d)
{
    v += d;
    if (v < 0.0f) { v = 0.0f; }
    return v;
}

/* 手柄调参：按 CurrPID/CurrParam 改 g_ctrl 里对应的参数
 * （角度环/速度环/转向环的参数都在 g_ctrl 里，PID 任务每周期同步过去） */
static void Remote_TuneApply(uint8_t sel, int8_t adj, uint8_t stepType)
{
    float    d;
    uint8_t  pid;
    uint8_t  param;

    if (adj == 0)
    {
        return;
    }

    d     = ((stepType != 0U) ? 0.1f : 0.01f) * (float)adj;
    pid   = (uint8_t)(sel >> 4);
    param = (uint8_t)(sel & 0x0FU);

    switch (pid)
    {
    case 0:     /* 直立环 */
        if (param == 0U)      { g_ctrl.Kp = Remote_AddClamp(g_ctrl.Kp, d); }
        else if (param == 1U) { g_ctrl.Ki = Remote_AddClamp(g_ctrl.Ki, d); }
        else if (param == 2U) { g_ctrl.Kd = Remote_AddClamp(g_ctrl.Kd, d); }
        break;
    case 1:     /* 速度环 */
        if (param == 0U)      { g_ctrl.SpdKp = Remote_AddClamp(g_ctrl.SpdKp, d); }
        else if (param == 1U) { g_ctrl.SpdKi = Remote_AddClamp(g_ctrl.SpdKi, d); }
        else if (param == 2U) { g_ctrl.SpdKd = Remote_AddClamp(g_ctrl.SpdKd, d); }
        break;
    case 2:     /* 转向环 */
        if (param == 0U)      { g_ctrl.TurnKp = Remote_AddClamp(g_ctrl.TurnKp, d); }
        else if (param == 1U) { g_ctrl.TurnKi = Remote_AddClamp(g_ctrl.TurnKi, d); }
        else if (param == 2U) { g_ctrl.TurnKd = Remote_AddClamp(g_ctrl.TurnKd, d); }
        break;
    default:
        break;
    }
}

/* 把当前选中环的 PID 值回传给手柄显示（值 ×100 取整，大端） */
static void Remote_SendTelemetry(uint8_t pid)
{
    float   kp;
    float   ki;
    float   kd;
    int16_t v;

    switch (pid)
    {
    case 1:  kp = g_ctrl.SpdKp;  ki = g_ctrl.SpdKi;  kd = g_ctrl.SpdKd;  break;
    case 2:  kp = g_ctrl.TurnKp; ki = g_ctrl.TurnKi; kd = g_ctrl.TurnKd; break;
    default: kp = g_ctrl.Kp;     ki = g_ctrl.Ki;     kd = g_ctrl.Kd;     break;
    }

    NRF24L01_TxPacket[0] = 0xAA;

    v = (int16_t)(kp * 100.0f + 0.5f);
    NRF24L01_TxPacket[1] = (uint8_t)((v >> 8) & 0xFF);
    NRF24L01_TxPacket[2] = (uint8_t)(v & 0xFF);

    v = (int16_t)(ki * 100.0f + 0.5f);
    NRF24L01_TxPacket[3] = (uint8_t)((v >> 8) & 0xFF);
    NRF24L01_TxPacket[4] = (uint8_t)(v & 0xFF);

    v = (int16_t)(kd * 100.0f + 0.5f);
    NRF24L01_TxPacket[5] = (uint8_t)((v >> 8) & 0xFF);
    NRF24L01_TxPacket[6] = (uint8_t)(v & 0xFF);

    (void)NRF24L01_Send();      /* 内部会自动切回接收模式 */
}

void StartRemoteTask(void *argument)
{
    uint32_t tick;
    uint32_t now;

    (void)argument;

    tick = osKernelGetTickCount();

    for (;;)
    {
        /* 1) 收手柄数据包 */
        if (NRF24L01_Receive() == 1U)
        {
            if (NRF24L01_RxPacket[0] == 0x00U)
            {
                uint8_t  key      = NRF24L01_RxPacket[5];
                uint8_t  edit     = NRF24L01_RxPacket[6];
                uint8_t  sel      = NRF24L01_RxPacket[7];
                int8_t   lv       = (int8_t)NRF24L01_RxPacket[1];
                int8_t   rh       = (int8_t)NRF24L01_RxPacket[2];
                int8_t   adj      = (int8_t)NRF24L01_RxPacket[8];
                uint8_t  stepType = NRF24L01_RxPacket[9];

                s_lastRxMs = HAL_GetTick();
                s_link     = 1U;
                Remote_Link = 1U;

                /* 手柄在线 -> 打开转向环（默认关闭，避免没调好时乱转） */
                g_ctrl.TurnEnable = 1U;

                /* 启停键：和车上的 K1 一样，一键开关"直立环 + 速度环" */
                if (key == 1U)
                {
                    App_RequestRun((RunFlag != 0U) ? 0U : 1U);
                }

                if (RunFlag != 0U)
                {
                    if (edit == 0U)
                    {
                        /* 驾驶模式：左摇杆上下=前后速度，右摇杆左右=转向角速度 */
                        g_ctrl.SpdTarget  = (float)lv * REMOTE_SPEED_PER_UNIT;
                        g_ctrl.TurnTarget = (float)rh * REMOTE_TURN_PER_UNIT;
                    }
                    else
                    {
                        /* 调参模式：手柄发来的 adjust 直接改 PID */
                        Remote_TuneApply(sel, adj, stepType);
                    }
                }
                else
                {
                    g_ctrl.SpdTarget  = 0.0f;
                    g_ctrl.TurnTarget = 0.0f;
                }

                /* 2) 限速回传 PID 给手柄显示（100ms 一次，避免占满射频） */
                if ((HAL_GetTick() - s_lastTelemMs) >= REMOTE_TELEM_MS)
                {
                    s_lastTelemMs = HAL_GetTick();
                    Remote_SendTelemetry((uint8_t)(sel >> 4));
                }
            }
        }

        /* 3) 失联保护：300ms 没收到手柄 -> 摇杆目标清零，但【保持直立平衡】。
         *    ★ 不再直接停机：旋转/抖动时 NRF 链路瞬断很常见，直接停机反而会让
         *      正在平衡的车摔倒。真要停车请按手柄启停键或车上 K1。 */
        if ((s_link != 0U) && ((HAL_GetTick() - s_lastRxMs) > REMOTE_TIMEOUT_MS))
        {
            s_link = 0U;
            Remote_Link = 0U;
            g_ctrl.SpdTarget  = 0.0f;
            g_ctrl.TurnTarget = 0.0f;
        }

        /* 4) 10ms 周期 */
        tick += REMOTE_PERIOD_MS;
        now = osKernelGetTickCount();
        if ((int32_t)(now - tick) >= 0)
        {
            tick = now + REMOTE_PERIOD_MS;
        }
        (void)osDelayUntil(tick);
    }
}

/* 由 freertos.c 的 USER CODE 区调用，创建遥控任务（CubeMX 重新生成也不会丢） */
void RemoteTask_Create(void)
{
    static const osThreadAttr_t attr = {
        .name       = "RemoteTask",
        .stack_size = 128U * 4U,
        .priority   = (osPriority_t)osPriorityNormal,
    };

    (void)osThreadNew(StartRemoteTask, NULL, &attr);
}

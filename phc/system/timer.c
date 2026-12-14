#include "timer.h"

#include "cmsis_os2.h"

/* ==================== 状态标志 ==================== */
volatile uint8_t DebugFlag = 0;
volatile uint8_t RunFlag   = 0;

/* ==================== 直立环 + 速度环 + 转向环 可在线调参数 ==================== */
/* 默认值就是上电后的初始参数（2026-11-06 已按实测调好的值固定），
 * 运行中仍可被 VOFA+ 命令实时覆盖（掉电不保存，改默认值请改这里） */
CtrlParam_t g_ctrl =
{
    .Kp         = 5.62f,    /* 直立环（实测调好） */
    .Ki         = 0.06f,
    .Kd         = 0.67f,
    .Target     = 0.0f,     /* 直立目标角 = 0°，速度环使能后由速度环改写 */
    .ZeroOffset = 2.36f,    /* 机械零位（实测标定值） */
    .DeadZone   = 1.5f,     /* 最小输出补偿 */

    /* 速度环（实测调好，默认随 K1 一起开） */
    .SpdKp      = 3.4f,
    .SpdKi      = 0.05f,
    .SpdKd      = 0.0f,
    .SpdTarget  = 0.0f,
    .SpdOutMax  = 6.0f,     /* 速度环最多让车倾斜 6° */
    .SpdEnable  = 1U,       /* ★ K1 一键同时开直立环 + 速度环 */

    .EncSignL   = 1.0f,     /* 手推车"前进"时速度应为正，反了就改 -1 */
    .EncSignR   = 1.0f,

    /* 转向环：实测调好的值（tsign=-1 是因为陀螺/电机方向组合），
     * 默认关闭，NRF 手柄收到数据后会自动打开（见 app/task_remote.c） */
    .TurnKp      = 0.61f,
    .TurnKi      = 0.1f,
    .TurnKd      = 0.0f,
    .TurnTarget  = 0.0f,    /* 0 = 保持直线不转，手柄右摇杆会改写 */
    .TurnOutMax  = 30.0f,   /* 差速 PWM 最大 ±30 */
    .TurnSign    = -1.0f,   /* ★ 实测方向（原来 +1 会正反馈） */
    .TurnEnable  = 0U,
    .GzBias      = 0.0f,    /* 上电时 main.c 自动标定（车需静止） */
};

/* ==================== 角度 ==================== */
volatile float AngleRaw  = 0.0f;
volatile float Angle     = 0.0f;
volatile float YawRate   = 0.0f;    /* 偏航角速度 °/s，转向环反馈 */

/* ==================== 速度反馈 (单位: RPS) ==================== */
volatile float AveSpeed = 0.0f, DifSpeed = 0.0f;
volatile float LeftSpeed= 0.0f, RightSpeed= 0.0f;

/* ==================== PWM 控制量 ==================== */
int16_t LeftPWM = 0, RightPWM = 0;
int16_t AvePWM  = 0, DifPWM   = 0;

/* ==================== 中断运行状态监控 (如需保留) ==================== */
volatile uint16_t Serial_Timeout = 0;
int16_t AX, AY, AZ, GX, GY, GZ;
volatile float AngleAcc  = 0;
volatile float AngleGyro = 0;

// 如果你其他地方还在用 Timer_GetTick()，可以保留这个兼容函数
uint32_t Timer_GetTick(void)
{
    // 直接使用 FreeRTOS 的系统节拍替代原来的 sys_tick
    return osKernelGetTickCount();
}

/* ★ 1ms 节拍由 HAL timebase(TIM1) 提供：
 *    HAL_TIM_PeriodElapsedCallback() 在 Core/Src/main.c 里，
 *    那里已经调用 HAL_IncTick() 和 Key_Tick()。
 *    不要再写 Timer_Init() / 不要再重复启动 TIM1，否则会和 HAL 抢同一个定时器。 */

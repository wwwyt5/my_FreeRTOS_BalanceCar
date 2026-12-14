#include "task_main.h"
#include "Vofa.h"
#include "usart.h"
#include <string.h>
#include <math.h>

/* ============================================================================
 * 通信任务：USART2(蓝牙 JDY-33) <-> VOFA+
 *   上行：每 VOFA_TX_PERIOD_MS 发一帧波形数据（非阻塞，发不完就丢帧）
 *   下行：字节流状态机解析文本命令，例如
 *           kp=3.5     ki=0.12     kd=2.0
 *           pid=3.5,0.12,2.0
 *           target=0   dead=3      zero（当前姿态设为 0 度）
 *           run=1 / run=0 / start / stop
 *         命令带不带 \r\n 都能识别：没有换行时，静默 CMD_IDLE_MS 后自动结束。
 *
 * ★ 绝对不要在这里用 snprintf("%f") / sscanf("%f") / atof()：
 *   newlib-nano 的浮点 printf/scanf 内部会 malloc，且栈消耗约 500 字节，
 *   在原来 512 字节任务栈里会直接击穿堆栈 -> HardFault -> 屏幕卡死。
 *   这里用自写的整数解析/格式化，完全确定性、无堆分配。
 * ==========================================================================*/

/* ============================================================================
 * ★ 蓝牙文本命令调参已按需求关闭，改用 NRF24L01 手柄遥控/调参。
 *   BT_CMD_ENABLE = 0 : 只保留"蓝牙上行波形"给 VOFA+ 监视，不再解析任何下行命令
 *   BT_CMD_ENABLE = 1 : 恢复全部蓝牙调参命令（kp=/ki=/kd=/pid=/target=/dead=/
 *                       zero/setzero=/run=/speed=/turn=/wt=/gyrozero ...）
 * 需要临时恢复时把 0 改成 1 重新编译即可；下面的命令解析代码原样保留。
 * ==========================================================================*/
#define BT_CMD_ENABLE   0

#if BT_CMD_ENABLE
#define CMD_KEY_MAX     10U     /* 键名最大长度 "setzero" = 7 */
#define CMD_VAL_MAX     24U     /* 值最大长度 "3.5,0.12,2.0"    */
#define CMD_IDLE_MS     25U     /* 无换行时，静默多久认为一条命令结束 */
#define CMD_BYTES_PER_LOOP 64U  /* 每个周期最多处理多少字节，防止饿死别的任务 */

/* 解析状态机状态 */
#define PS_IDLE         0U      /* 空闲，等键名或单词命令开头 */
#define PS_KEY          1U      /* 正在读键名 */
#define PS_VALUE        2U      /* 正在读值 */
#define PS_KEY_SPACE    3U      /* 键名后跟了空格，等值 */

static uint8_t  s_ps = PS_IDLE;
static char     s_key[CMD_KEY_MAX];
static uint8_t  s_keyLen = 0U;
static char     s_val[CMD_VAL_MAX];
static uint8_t  s_valLen = 0U;
static uint32_t s_lastByteMs = 0U;

/* ============================ 基础工具 ============================ */
static float Cmd_Clampf(float v, float lo, float hi)
{
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

static char *Cmd_Trim(char *s)
{
    char *end;

    while ((*s == ' ') || (*s == '\t'))
    {
        s++;
    }
    end = s + strlen(s);
    while ((end > s) && ((end[-1] == ' ') || (end[-1] == '\t') || (end[-1] == '\r')))
    {
        end--;
    }
    *end = '\0';
    return s;
}

static uint8_t Cmd_EqualNoCase(const char *a, const char *b)
{
    while ((*a != '\0') && (*b != '\0'))
    {
        char ca = *a;
        char cb = *b;
        if ((ca >= 'A') && (ca <= 'Z')) { ca = (char)(ca + 32); }
        if ((cb >= 'A') && (cb <= 'Z')) { cb = (char)(cb + 32); }
        if (ca != cb) { return 0U; }
        a++;
        b++;
    return (uint8_t)((*a == '\0') && (*b == '\0'));
}

/* 解析十进制浮点数（支持符号 / 小数 / 科学计数法），要求整串都被消费掉 */
static uint8_t Cmd_ParseFloat(const char *s, float *out)
{
    uint8_t neg = 0U;
    uint8_t digits = 0U;
    float v = 0.0f;
    int16_t exp = 0;
    int16_t i;

    while ((*s == ' ') || (*s == '\t')) { s++; }

    if ((*s == '+') || (*s == '-'))
    {
        neg = (uint8_t)(*s == '-');
        s++;
    }

    while ((*s >= '0') && (*s <= '9'))
    {
        v = v * 10.0f + (float)(*s - '0');
        s++;
        digits++;
    }
    if (*s == '.')
    {
        float scale = 0.1f;
        s++;
        while ((*s >= '0') && (*s <= '9'))
        {
            v += (float)(*s - '0') * scale;
            scale *= 0.1f;
            s++;
            digits++;
        }
    }
    if (digits == 0U) { return 0U; }

    if ((*s == 'e') || (*s == 'E'))
    {
        uint8_t eneg = 0U;
        int16_t e = 0;
        uint8_t ed = 0U;
        s++;
        if ((*s == '+') || (*s == '-'))
        {
            eneg = (uint8_t)(*s == '-');
            s++;
        }
        while ((*s >= '0') && (*s <= '9'))
        {
            e = (int16_t)(e * 10 + (*s - '0'));
            if (e > 38) { e = 38; }
            s++;
            ed++;
        }
        if (ed == 0U) { return 0U; }
        exp = (int16_t)(eneg ? -e : e);
    }

    while ((*s == ' ') || (*s == '\t')) { s++; }
    if (*s != '\0') { return 0U; }

    for (i = 0; i < exp; i++) { v *= 10.0f; }
    for (i = 0; i > exp; i--) { v *= 0.1f; }

    *out = (neg != 0U) ? -v : v;
    return 1U;
}

/* ============================ 参数设置 ============================ */
static void Cmd_SetKp(float v)     { g_ctrl.Kp = Cmd_Clampf(v, 0.0f, 500.0f); }
static void Cmd_SetKi(float v)     { g_ctrl.Ki = Cmd_Clampf(v, 0.0f, 100.0f); }
static void Cmd_SetKd(float v)     { g_ctrl.Kd = Cmd_Clampf(v, 0.0f, 500.0f); }
static void Cmd_SetTarget(float v) { g_ctrl.Target = Cmd_Clampf(v, -45.0f, 45.0f); }
static void Cmd_SetDead(float v)   { g_ctrl.DeadZone = Cmd_Clampf(v, 0.0f, 100.0f); }

static void Cmd_SetZero(float v)
{
    g_ctrl.ZeroOffset = Cmd_Clampf(v, -180.0f, 180.0f);
    Angle = AngleRaw - g_ctrl.ZeroOffset;
}

static void Cmd_SetRun(float v)
{
    App_RequestRun((v >= 0.5f) ? 1U : 0U);
}

/* ---------------- 速度环参数 ---------------- */
static void Cmd_SetSpdKp(float v)    { g_ctrl.SpdKp = Cmd_Clampf(v, 0.0f, 500.0f); }
static void Cmd_SetSpdKi(float v)    { g_ctrl.SpdKi = Cmd_Clampf(v, 0.0f, 100.0f); }
static void Cmd_SetSpdKd(float v)    { g_ctrl.SpdKd = Cmd_Clampf(v, 0.0f, 500.0f); }
static void Cmd_SetSpdMax(float v)   { g_ctrl.SpdOutMax = Cmd_Clampf(v, 0.0f, 15.0f); }
static void Cmd_SetSpdTarget(float v){ g_ctrl.SpdTarget = Cmd_Clampf(v, -5.0f, 5.0f); }

static void Cmd_SetSpeedEnable(float v)
{
    g_ctrl.SpdEnable = (v >= 0.5f) ? 1U : 0U;
    if (g_ctrl.SpdEnable == 0U)
    {
        /* 关速度环时把目标角交还给手动 target（默认回 0） */
        g_ctrl.Target = 0.0f;
    }
}

static void Cmd_SetEncSignL(float v) { g_ctrl.EncSignL = (v >= 0.0f) ? 1.0f : -1.0f; }
static void Cmd_SetEncSignR(float v) { g_ctrl.EncSignR = (v >= 0.0f) ? 1.0f : -1.0f; }

static void Cmd_SetEncSignBoth(float v)
{
    g_ctrl.EncSignL = (v >= 0.0f) ? 1.0f : -1.0f;
    g_ctrl.EncSignR = (v >= 0.0f) ? 1.0f : -1.0f;
}

/* ---------------- 转向环参数 ---------------- */
static void Cmd_SetTurnKp(float v)    { g_ctrl.TurnKp = Cmd_Clampf(v, 0.0f, 500.0f); }
static void Cmd_SetTurnKi(float v)    { g_ctrl.TurnKi = Cmd_Clampf(v, 0.0f, 100.0f); }
static void Cmd_SetTurnKd(float v)    { g_ctrl.TurnKd = Cmd_Clampf(v, 0.0f, 500.0f); }
static void Cmd_SetTurnMax(float v)   { g_ctrl.TurnOutMax = Cmd_Clampf(v, 0.0f, 100.0f); }
static void Cmd_SetTurnTarget(float v){ g_ctrl.TurnTarget = Cmd_Clampf(v, -720.0f, 720.0f); }

static void Cmd_SetTurnEnable(float v)
{
    g_ctrl.TurnEnable = (v >= 0.5f) ? 1U : 0U;
    if (g_ctrl.TurnEnable == 0U)
    {
        TurnPID.Out = 0.0f;      /* 关转向环，差速立刻归零 */
    }
}

static void Cmd_SetTurnSign(float v) { g_ctrl.TurnSign = (v >= 0.0f) ? 1.0f : -1.0f; }

/* 陀螺 Z 轴零偏标定：车静止时发一次，用当前 GZ 原始值当零偏 */
static void Cmd_GyroZero(void)
{
    g_ctrl.GzBias = (float)GZ;
    YawRate = 0.0f;
}

/* pid=Kp,Ki,Kd */
static void Cmd_SetPid3(char *val)
{
    char *p1 = val;
    char *p2 = strchr(p1, ',');
    char *p3;
    float kp;
    float ki;
    float kd;

    if (p2 == 0) { return; }
    *p2 = '\0';
    p3 = strchr(p2 + 1, ',');
    if (p3 == 0) { return; }
    *p3 = '\0';

    if ((Cmd_ParseFloat(p1, &kp) != 0U) &&
        (Cmd_ParseFloat(p2 + 1, &ki) != 0U) &&
        (Cmd_ParseFloat(p3 + 1, &kd) != 0U))
    {
        Cmd_SetKp(kp);
        Cmd_SetKi(ki);
        Cmd_SetKd(kd);
    }
}

/* 无 '=' 的单词命令（带换行或静默结束时触发） */
static void Cmd_DispatchWord(char *word)
{
    char *w = Cmd_Trim(word);

    if (*w == '\0')
    {
        return;
    }
    if ((Cmd_EqualNoCase(w, "start")) || (Cmd_EqualNoCase(w, "on")) || (Cmd_EqualNoCase(w, "run")))
    {
        App_RequestRun(1U);
    }
    else if ((Cmd_EqualNoCase(w, "stop")) || (Cmd_EqualNoCase(w, "off")))
    {
        App_RequestRun(0U);
    }
    else if (Cmd_EqualNoCase(w, "zero"))
    {
        Cmd_SetZero(AngleRaw);
    }
    else if (Cmd_EqualNoCase(w, "gyrozero"))
    {
        Cmd_GyroZero();
    }
    else
    {
        /* 未知命令忽略（例如蓝牙模块的 "CONNECTED" 状态文本） */
    }
}

/* key=value 统一分发 */
static void Cmd_DispatchKeyVal(char *key, char *val)
{
    float v;

    if (Cmd_EqualNoCase(key, "pid"))
    {
        Cmd_SetPid3(val);
        return;
    }
    /* setzero=1: 把当前姿态标定为直立零点（数值命令，没有换行也能生效） */
    if (Cmd_EqualNoCase(key, "setzero"))
    {
        if ((Cmd_ParseFloat(val, &v) != 0U) && (v >= 0.5f))
        {
            Cmd_SetZero(AngleRaw);
        }
        return;
    }
    if (Cmd_ParseFloat(val, &v) == 0U)
    {
        return;
    }

    if (Cmd_EqualNoCase(key, "kp"))           { Cmd_SetKp(v); }
    else if (Cmd_EqualNoCase(key, "ki"))      { Cmd_SetKi(v); }
    else if (Cmd_EqualNoCase(key, "kd"))      { Cmd_SetKd(v); }
    else if (Cmd_EqualNoCase(key, "target"))  { Cmd_SetTarget(v); }
    else if (Cmd_EqualNoCase(key, "tgt"))     { Cmd_SetTarget(v); }
    else if (Cmd_EqualNoCase(key, "dead"))    { Cmd_SetDead(v); }
    else if (Cmd_EqualNoCase(key, "zero"))    { Cmd_SetZero(v); }
    else if (Cmd_EqualNoCase(key, "run"))     { Cmd_SetRun(v); }
    else if (Cmd_EqualNoCase(key, "enable"))  { Cmd_SetRun(v); }
    /* 速度环 */
    else if (Cmd_EqualNoCase(key, "skp"))     { Cmd_SetSpdKp(v); }
    else if (Cmd_EqualNoCase(key, "ski"))     { Cmd_SetSpdKi(v); }
    else if (Cmd_EqualNoCase(key, "skd"))     { Cmd_SetSpdKd(v); }
    else if (Cmd_EqualNoCase(key, "smax"))    { Cmd_SetSpdMax(v); }
    else if (Cmd_EqualNoCase(key, "vt"))      { Cmd_SetSpdTarget(v); }
    else if (Cmd_EqualNoCase(key, "speed"))   { Cmd_SetSpeedEnable(v); }
    /* 编码器方向标定 */
    else if (Cmd_EqualNoCase(key, "esign"))   { Cmd_SetEncSignBoth(v); }
    else if (Cmd_EqualNoCase(key, "lsign"))   { Cmd_SetEncSignL(v); }
    else if (Cmd_EqualNoCase(key, "rsign"))   { Cmd_SetEncSignR(v); }
    /* 转向环 */
    else if (Cmd_EqualNoCase(key, "tkp"))     { Cmd_SetTurnKp(v); }
    else if (Cmd_EqualNoCase(key, "tki"))     { Cmd_SetTurnKi(v); }
    else if (Cmd_EqualNoCase(key, "tkd"))     { Cmd_SetTurnKd(v); }
    else if (Cmd_EqualNoCase(key, "tmax"))    { Cmd_SetTurnMax(v); }
    else if (Cmd_EqualNoCase(key, "wt"))      { Cmd_SetTurnTarget(v); }
    else if (Cmd_EqualNoCase(key, "turn"))    { Cmd_SetTurnEnable(v); }
    else if (Cmd_EqualNoCase(key, "tsign"))   { Cmd_SetTurnSign(v); }
    else if (Cmd_EqualNoCase(key, "gzb"))     { g_ctrl.GzBias = Cmd_Clampf(v, -20000.0f, 20000.0f); }
    else { /* 未知键，忽略 */ }
}

/* ============================ 字节流状态机 ============================ */
static void Cmd_ResetParser(void)
{
    s_ps = PS_IDLE;
    s_keyLen = 0U;
    s_valLen = 0U;
}

static void Cmd_FinishValue(void)
{
    char *k;
    char *v;
    size_t vl;

    s_key[s_keyLen] = '\0';
    s_val[s_valLen] = '\0';

    k = Cmd_Trim(s_key);
    v = Cmd_Trim(s_val);
    vl = strlen(v);
    /* 去掉值尾部多余逗号，例如 "kp=3.5,kd=2" 里值会读到 "3.5," */
    while ((vl > 0U) && (v[vl - 1U] == ','))
    {
        v[vl - 1U] = '\0';
        vl--;
    }
    if ((*k != '\0') && (vl > 0U))
    {
        Cmd_DispatchKeyVal(k, v);
    }
    Cmd_ResetParser();
}

static void Cmd_FeedByte(uint8_t c)
{
    uint8_t is_alpha = (uint8_t)(((c >= 'a') && (c <= 'z')) ||
                                 ((c >= 'A') && (c <= 'Z')) ||
                                 (c == '_'));
    uint8_t is_num   = (uint8_t)(((c >= '0') && (c <= '9')) ||
                                 (c == '+') || (c == '-') || (c == '.') || (c == ','));

    for (;;)
    {
        switch (s_ps)
        {
        case PS_IDLE:
            if (is_alpha != 0U)
            {
                s_keyLen = 0U;
                s_key[s_keyLen++] = (char)c;
                s_ps = PS_KEY;
            }
            return;

        case PS_KEY:
            if (is_alpha != 0U)
            {
                if (s_keyLen < (uint8_t)(CMD_KEY_MAX - 1U))
                {
                    s_key[s_keyLen++] = (char)c;
                }
                return;
            }
            if (c == '=')
            {
                s_valLen = 0U;
                s_ps = PS_VALUE;
                return;
            }
            s_key[s_keyLen] = '\0';
            if (c == ' ')
            {
                s_ps = PS_KEY_SPACE;    /* 可能是 "kp 3.5" */
                return;
            }
            Cmd_DispatchWord(s_key);    /* 分隔符 => 单词命令结束 */
            Cmd_ResetParser();
            return;

        case PS_VALUE:
            if (is_num != 0U)
            {
                if (s_valLen < (uint8_t)(CMD_VAL_MAX - 1U))
                {
                    s_val[s_valLen++] = (char)c;
                }
                return;
            }
            if ((c == ' ') && (s_valLen == 0U))
            {
                return;                 /* "pid= 1,2,3" 这种空格跳过 */
            }
            Cmd_FinishValue();
            if (is_alpha != 0U)
            {
                continue;               /* 这个字节是下一条命令的键名开头 */
            }
            return;

        case PS_KEY_SPACE:
            if (c == ' ')
            {
                return;
            }
            if (is_num != 0U)
            {
                s_valLen = 0U;
                s_val[s_valLen++] = (char)c;
                s_ps = PS_VALUE;
                return;
            }
            s_key[s_keyLen] = '\0';
            Cmd_DispatchWord(s_key);
            Cmd_ResetParser();
            if (is_alpha != 0U)
            {
                continue;
            }
            return;

        default:
            Cmd_ResetParser();
            return;
        }
    }
}

/* 没有换行符时，靠静默超时结束命令（滑块/按钮命令常常不带 \r\n） */
static void Cmd_FlushIdle(void)
{
    if (s_ps == PS_IDLE)
    {
        return;
    }
    if ((HAL_GetTick() - s_lastByteMs) < CMD_IDLE_MS)
    {
        return;
    }
    if (s_ps == PS_VALUE)
    {
        Cmd_FinishValue();
    }
    else
    {
        s_key[s_keyLen] = '\0';
        Cmd_DispatchWord(s_key);
        Cmd_ResetParser();
    }
}

#endif /* BT_CMD_ENABLE  —— 蓝牙调参命令解析代码结束（=0 时整段不参与编译） */

/* ============================ UART 回调 ============================ */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        Vofa_RxCpltCallback();
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        Vofa_ErrorCallback();
    }
}

/* ============================ 任务主体 ============================ */
void StartCommTask(void *argument)
{
    uint32_t tick;
    uint32_t period;
    uint32_t now;
#if BT_CMD_ENABLE
    uint32_t i;
    uint8_t  b;
#endif
    float    ch[5];

    (void)argument;

    /* 丢掉上电瞬间蓝牙模块输出的杂波/AT 回显, 防止被当成命令 */
    Vofa_FlushRx();
#if BT_CMD_ENABLE
    Cmd_ResetParser();
#endif

    period = Vofa_GetTxPeriodMs();
    tick = osKernelGetTickCount();

    for (;;)
    {
        /* 0) 补挂下行接收：HAL_UART_Receive_IT 有 __HAL_LOCK，
         *    极端情况下可能返回 HAL_BUSY 且把 RXNE 中断关掉，导致蓝牙"永久失聪" */
        Vofa_RxReArm();

        /* 1) 上行波形：5 通道 -> VOFA+ 的 I0~I4
         *    I0 = 实际角度(°)      I1 = 目标角度(°)
         *    I2 = 平均速度(RPS)    I3 = 偏航角速度(°/s)  I4 = 实际 PWM
         *    （速度环使能后 I1 就是速度环输出=目标倾斜角）                 */
        ch[0] = Angle;
        ch[1] = g_ctrl.Target;
        ch[2] = AveSpeed;
        ch[3] = YawRate;
        ch[4] = (float)AvePWM;
        Vofa_SendChannels(ch, 5U);

        /* 2) 下行：蓝牙调参命令已关闭（BT_CMD_ENABLE=0），
         *    改为 NRF24L01 手柄遥控（见 app/task_remote.c）。
         *    这里只保留清空接收缓冲，避免蓝牙杂波把环形缓冲撑满。 */
#if BT_CMD_ENABLE
        /* 每周期最多处理 CMD_BYTES_PER_LOOP 个字节，防止饿死别的任务 */
        for (i = 0U; i < CMD_BYTES_PER_LOOP; i++)
        {
            if (Vofa_ReadByte(&b) == 0U)
            {
                break;
            }
            s_lastByteMs = HAL_GetTick();
            Cmd_FeedByte(b);
        }
        Cmd_FlushIdle();
#else
        Vofa_FlushRx();
#endif

        /* 3) 周期延时（补偿累计漂移；万一落后太多就重新对齐） */
        tick += period;
        now = osKernelGetTickCount();
        if ((int32_t)(now - tick) >= 0)
        {
            tick = now + period;
        }
        (void)osDelayUntil(tick);
    }
}

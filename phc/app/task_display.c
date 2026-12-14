#include "task_main.h"
#include "oled.h"
#include "font.h"
#include "Vofa.h"
#include "fmt.h"
#include <string.h>

/* ============================================================================
 * OLED 显示任务（约 5Hz，6 行 @8x6 字体隔 10px）
 * ----------------------------------------------------------------------------
 * ★ 全部用 Fmt_Fixed / 手写拼接，不用 snprintf("%f")：
 *   newlib-nano 的浮点 printf 会 malloc，且栈消耗约 500 字节，
 *   之前在 512B 通信任务栈里并发打印，是整机卡死的元凶。
 *
 *   1: A:角度      T:目标角
 *   2: L:/R: 左右轮速度(RPS，核对编码器方向)
 *   3: V:平均速度  W:偏航角速度(°/s，转向环反馈)
 *   4: P:平均PWM   D:差速PWM
 *   5: Kp / Kd（直立环参数）
 *   6: R运行 S速度环 U转向环 + TX 帧计数
 * ==========================================================================*/

static void Disp_Cat(char *dst, uint16_t size, const char *s)
{
    uint16_t n = (uint16_t)strlen(dst);

    while ((*s != '\0') && ((uint16_t)(n + 1U) < size))
    {
        dst[n] = *s;
        n++;
        s++;
    }
    dst[n] = '\0';
}

static void Disp_CatF(char *dst, uint16_t size, float v, uint8_t dec)
{
    uint16_t n = (uint16_t)strlen(dst);

    if ((uint16_t)(n + 2U) >= size)
    {
        return;
    }
    (void)Fmt_Fixed(&dst[n], (uint16_t)(size - n), v, dec);
}

static void Disp_CatU(char *dst, uint16_t size, uint32_t v)
{
    char     tmp[11];
    uint8_t  t = 0U;
    uint16_t n = (uint16_t)strlen(dst);

    if (v == 0U)
    {
        tmp[t++] = '0';
    }
    while ((v != 0U) && (t < sizeof(tmp)))
    {
        tmp[t++] = (char)('0' + (uint8_t)(v % 10U));
        v /= 10U;
    }
    while ((t > 0U) && ((uint16_t)(n + 1U) < size))
    {
        dst[n] = tmp[--t];
        n++;
    }
    dst[n] = '\0';
}

void StartDisplayTask(void *argument)
{
    char line[24];

    (void)argument;

    for (;;)
    {
        OLED_NewFrame();

        /* 第 1 行：实际角度 / 目标角度 */
        line[0] = '\0';
        Disp_Cat(line, (uint16_t)sizeof(line), "A:");
        Disp_CatF(line, (uint16_t)sizeof(line), Angle, 1U);
        Disp_Cat(line, (uint16_t)sizeof(line), " T:");
        Disp_CatF(line, (uint16_t)sizeof(line), g_ctrl.Target, 1U);
        OLED_PrintASCIIString(0, 0, line, &afont8x6, OLED_COLOR_NORMAL);

        /* 第 2 行：左右轮速度（RPS）—— 手推车"正 PWM 方向"时应同为正 */
        line[0] = '\0';
        Disp_Cat(line, (uint16_t)sizeof(line), "L:");
        Disp_CatF(line, (uint16_t)sizeof(line), LeftSpeed, 2U);
        Disp_Cat(line, (uint16_t)sizeof(line), " R:");
        Disp_CatF(line, (uint16_t)sizeof(line), RightSpeed, 2U);
        OLED_PrintASCIIString(0, 10, line, &afont8x6, OLED_COLOR_NORMAL);

        /* 第 3 行：平均速度 / 偏航角速度（转向环反馈） */
        line[0] = '\0';
        Disp_Cat(line, (uint16_t)sizeof(line), "V:");
        Disp_CatF(line, (uint16_t)sizeof(line), AveSpeed, 2U);
        Disp_Cat(line, (uint16_t)sizeof(line), " W:");
        Disp_CatF(line, (uint16_t)sizeof(line), YawRate, 1U);
        OLED_PrintASCIIString(0, 20, line, &afont8x6, OLED_COLOR_NORMAL);

        /* 第 4 行：平均 PWM / 差速 PWM */
        line[0] = '\0';
        Disp_Cat(line, (uint16_t)sizeof(line), "P:");
        Disp_CatF(line, (uint16_t)sizeof(line), (float)AvePWM, 0U);
        Disp_Cat(line, (uint16_t)sizeof(line), " D:");
        Disp_CatF(line, (uint16_t)sizeof(line), (float)DifPWM, 0U);
        OLED_PrintASCIIString(0, 30, line, &afont8x6, OLED_COLOR_NORMAL);

        /* 第 5 行：直立环参数（速度/转向环参数在上位机上看） */
        line[0] = '\0';
        Disp_Cat(line, (uint16_t)sizeof(line), "Kp");
        Disp_CatF(line, (uint16_t)sizeof(line), g_ctrl.Kp, 2U);
        Disp_Cat(line, (uint16_t)sizeof(line), " Kd");
        Disp_CatF(line, (uint16_t)sizeof(line), g_ctrl.Kd, 2U);
        OLED_PrintASCIIString(0, 40, line, &afont8x6, OLED_COLOR_NORMAL);

        /* 第 6 行：运行 / 速度环 / 转向环 / 手柄链路 状态 + TX 计数
         * R=直立环  S=速度环  U=转向环  N=手柄在线(1)/失联(0)  TX=已发帧数 */
        line[0] = '\0';
        Disp_Cat(line, (uint16_t)sizeof(line), (RunFlag != 0U) ? "R1" : "R0");
        Disp_Cat(line, (uint16_t)sizeof(line), (g_ctrl.SpdEnable != 0U) ? "S1" : "S0");
        Disp_Cat(line, (uint16_t)sizeof(line), (g_ctrl.TurnEnable != 0U) ? "U1" : "U0");
        Disp_Cat(line, (uint16_t)sizeof(line), (Remote_Link != 0U) ? " N1" : " N0");
        Disp_Cat(line, (uint16_t)sizeof(line), " T:");
        Disp_CatU(line, (uint16_t)sizeof(line), (uint32_t)Vofa_TxCount % 100000U);
        OLED_PrintASCIIString(0, 50, line, &afont8x6, OLED_COLOR_NORMAL);

        OLED_ShowFrame();

        /* 100kHz I2C 刷一帧约 100ms，再 +100ms 延时，实际约 5Hz，够看 */
        (void)osDelay(100U);
    }
}

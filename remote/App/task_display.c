// #include "task_main.h"
// #include "oled.h"   // 你的 OLED 驱动头文件
// #include "stdio.h"  // 用于 snprintf
//
// void StartDisplayTask(void *argument)
// {
//     // 把 buf 定义在循环外面，避免每次循环都在栈上重新分配
//     char buf[30];
//
//     for (;;)
//     {
//         // 【关键】获取 OLED 互斥锁，防止其他任务同时使用 SPI/I2C 导致花屏
//         if (osMutexAcquire(OLEDMutexHandle, portMAX_DELAY) == osOK)
//         {
//             OLED_NewFrame();
//
//             if (EditMode == 0)
//             {
//                 snprintf(buf, sizeof(buf), "== DRIVE MODE ==");
//                 OLED_PrintASCIIString(0, 0, buf, &afont8x6, OLED_COLOR_NORMAL);
//
//                 snprintf(buf, sizeof(buf), "LV:%+04d RH:%+04d", LV, RH);
//                 OLED_PrintASCIIString(0, 16, buf, &afont8x6, OLED_COLOR_NORMAL);
//             }
//             else
//             {
//                 const char* pid_names[] = {"Angle", "Speed", "Turn"};
//                 const char* param_names[] = {"Kp", "Ki", "Kd"};
//
//                 // 第 0 行：显示当前状态是“选择中(SEL)”还是“已锁定(LOCK)”
//                 snprintf(buf, sizeof(buf), "== TUNING %s ==", IsLocked ? "LOCK" : "SEL");
//                 OLED_PrintASCIIString(0, 0, buf, &afont8x6, OLED_COLOR_NORMAL);
//
//                 // 第 16 行：显示当前选中的环和参数，以及步长
//                 snprintf(buf, sizeof(buf), "%s-%s Step:%.2f", pid_names[CurrPID], param_names[CurrParam], StepSize);
//                 OLED_PrintASCIIString(0, 16, buf, &afont8x6, OLED_COLOR_NORMAL);
//
//                 // 第 32 行：显示小车回传的实际数值 (选中的高亮)
//                 if (CurrParam == 0) snprintf(buf, sizeof(buf), ">Kp:%.2f", display_kp);
//                 else                snprintf(buf, sizeof(buf), " Kp:%.2f", display_kp);
//                 OLED_PrintASCIIString(0, 32, buf, &afont8x6, OLED_COLOR_NORMAL);
//
//                 // 第 48 行：显示剩下的实际数值 (选中的高亮)
//                 if (CurrParam == 1) snprintf(buf, sizeof(buf), ">Ki:%.2f Kd:%.2f", display_ki, display_kd);
//                 else if (CurrParam == 2) snprintf(buf, sizeof(buf), " Ki:%.2f>Kd:%.2f", display_ki, display_kd);
//                 else snprintf(buf, sizeof(buf), " Ki:%.2f Kd:%.2f", display_ki, display_kd);
//                 OLED_PrintASCIIString(0, 48, buf, &afont8x6, OLED_COLOR_NORMAL);
//             }
//
//             OLED_ShowFrame();
//
//             // 释放互斥锁
//             osMutexRelease(OLEDMutexHandle);
//         }
//
//         // 原代码的软件计时替换为 RTOS 原生延时，彻底让出 CPU 50ms
//         osDelay(50);
//     }
// }

//..........................................//

// #include "task_main.h"
// #include "oled.h"
// #include "stdio.h"
// #include "string.h"
//
// #define SCREEN_W 128
//
// /* ============ UI 辅助函数 ============ */
//
// /* 反色标题栏（文字居中） */
// static void DrawTitleBar(const char *title, const ASCIIFont *font, uint8_t y)
// {
//     uint8_t h = font->h;
//     uint8_t w = (uint8_t)strlen(title) * font->w;
//     uint8_t x = (w < SCREEN_W) ? (uint8_t)((SCREEN_W - w) / 2) : 0;
//
//     OLED_DrawFilledRectangle(0, y, SCREEN_W, h, OLED_COLOR_NORMAL);
//     OLED_PrintASCIIString(x, y, (char *)title, font, OLED_COLOR_REVERSED);
// }
//
// /* 整行反色高亮 */
// static void DrawHighlightRow(uint8_t y, uint8_t h, const char *text, const ASCIIFont *font)
// {
//     OLED_DrawFilledRectangle(0, y, SCREEN_W, h, OLED_COLOR_NORMAL);
//     OLED_PrintASCIIString(3, y, (char *)text, font, OLED_COLOR_REVERSED);
// }
//
// /* 打印字符串的 wrapper，避免到处 (char*) 强转 */
// static void PrintStr(uint8_t x, uint8_t y, const char *s, const ASCIIFont *font, OLED_ColorMode color)
// {
//     OLED_PrintASCIIString(x, y, (char *)s, font, color);
// }
//
// /* ============ 页面绘制 ============ */
//
// /* 驱动显示页：大字显示 LV / RH，底部加分隔线 */
// static void DrawDrivePage(void)
// {
//     char buf[24];
//
//     DrawTitleBar("DRIVE MODE", &afont12x6, 0);
//
//     /* LV */
//     PrintStr(4, 18, "LV", &afont12x6, OLED_COLOR_NORMAL);
//     snprintf(buf, sizeof(buf), "%+05d", (int)LV);
//     PrintStr(28, 16, buf, &afont16x8, OLED_COLOR_NORMAL);
//
//     /* RH */
//     PrintStr(4, 38, "RH", &afont12x6, OLED_COLOR_NORMAL);
//     snprintf(buf, sizeof(buf), "%+05d", (int)RH);
//     PrintStr(28, 36, buf, &afont16x8, OLED_COLOR_NORMAL);
//
//     /* 底部分隔线 */
//     OLED_DrawLine(0, 55, SCREEN_W - 1, 55, OLED_COLOR_NORMAL);
// }
//
// /* PID 调参页：三行纵向排列，选中行反色高亮 */
// static void DrawTuningPage(void)
// {
//     char buf[24];
//     const char *pid_names[]   = {"ANGLE", "SPEED", "TURN"};
//     const char *param_names[] = {"Kp", "Ki", "Kd"};
//     float values[3] = {display_kp, display_ki, display_kd};
//     const uint8_t row_y[3] = {12, 26, 40};
//
//     /* 标题栏: "ANGLE - LOCK" / "ANGLE - SEL" */
//     snprintf(buf, sizeof(buf), "%s - %s", pid_names[CurrPID], IsLocked ? "LOCK" : "SEL");
//     DrawTitleBar(buf, &afont8x6, 0);
//
//     /* 三行参数 */
//     for (int i = 0; i < 3; i++)
//     {
//         snprintf(buf, sizeof(buf), "%s:%8.2f", param_names[i], values[i]);
//         if (i == CurrParam)
//             DrawHighlightRow(row_y[i], 12, buf, &afont12x6);
//         else
//             PrintStr(3, row_y[i], buf, &afont12x6, OLED_COLOR_NORMAL);
//     }
//
//     /* 底部步长 */
//     snprintf(buf, sizeof(buf), "Step:%.2f", StepSize);
//     PrintStr(4, 55, buf, &afont8x6, OLED_COLOR_NORMAL);
// }
//
// /* ============ 任务入口 ============ */
//
// void StartDisplayTask(void *argument)
// {
//     for (;;)
//     {
//         if (osMutexAcquire(OLEDMutexHandle, portMAX_DELAY) == osOK)
//         {
//             OLED_NewFrame();
//
//             if (EditMode == 0)
//                 DrawDrivePage();
//             else
//                 DrawTuningPage();
//
//             OLED_ShowFrame();
//             osMutexRelease(OLEDMutexHandle);
//         }
//
//         osDelay(50);
//     }
// }


//.....................................................//

#include "task_main.h"
#include "oled.h"
#include "stdio.h"
#include "string.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

#define SCREEN_W 128
#define SCREEN_H 64

/* ============ 速度表参数（按需改） ============ */
#define SPEED_MAX      100       /* 满量程，|LV| 达到它就顶到最右 */
#define GAUGE_CX       64
#define GAUGE_CY       40
#define GAUGE_R        34
#define GAUGE_SPAN     75.0f     /* 单边摆角，弧从 15° 到 165° */
#define NEEDLE_LEN     28
#define GAUGE_TICK_LEN 7

/* ============ 工具函数 ============ */

static int iround(float x) {
    return (int)(x + (x >= 0.0f ? 0.5f : -0.5f));
}

static void PrintStr(uint8_t x, uint8_t y, const char *s,
                     const ASCIIFont *font, OLED_ColorMode color)
{
    OLED_PrintASCIIString(x, y, (char *)s, font, color);
}

static void DrawArc(int cx, int cy, int r, float start_deg, float end_deg,
                    OLED_ColorMode color)
{
    for (float a = start_deg; a <= end_deg; a += 0.5f) {
        float rad = a * M_PI / 180.0f;
        int x = cx + iround(r * cosf(rad));
        int y = cy - iround(r * sinf(rad));
        if (x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H)
            OLED_SetPixel((uint8_t)x, (uint8_t)y, color);
    }
}

static void DrawNeedle(int cx, int cy, int length, float angle_deg,
                       OLED_ColorMode color)
{
    float rad = angle_deg * M_PI / 180.0f;
    float dx = cosf(rad);
    float dy = -sinf(rad);
    int ex = cx + iround(dx * length);
    int ey = cy + iround(dy * length);

    for (int t = -1; t <= 1; t++) {
        int ox = iround(-dy * t);
        int oy = iround( dx * t);
        int sx = cx + ox, sy = cy + oy;
        int tx = ex + ox, ty = ey + oy;
        if (sx < 0 || sx >= SCREEN_W || sy < 0 || sy >= SCREEN_H) continue;
        if (tx < 0 || tx >= SCREEN_W || ty < 0 || ty >= SCREEN_H) continue;
        OLED_DrawLine((uint8_t)sx, (uint8_t)sy,
                      (uint8_t)tx, (uint8_t)ty, color);
    }
}

/* ============ 速度表（只读 |LV|，不区分正负） ============ */

static void DrawSpeedGauge(int lv_raw)
{
    /* 1. 取绝对值并钳位到满量程 */
    float speed = fabsf((float)lv_raw);
    if (speed > (float)SPEED_MAX) speed = (float)SPEED_MAX;

    /* 2. 外弧（15° ~ 165°，即左上到右上整段） */
    DrawArc(GAUGE_CX, GAUGE_CY, GAUGE_R,
            90.0f - GAUGE_SPAN, 90.0f + GAUGE_SPAN,
            OLED_COLOR_NORMAL);

    /* 3. 5 档刻度：0 / 1/4 / 1/2 / 3/4 / 满 */
    for (int i = 0; i <= 4; i++) {
        float frac = (float)i / 4.0f;
        float a    = (90.0f + GAUGE_SPAN) - frac * (2.0f * GAUGE_SPAN);
        float rad  = a * M_PI / 180.0f;

        int is_major = (i == 0 || i == 2 || i == 4);
        int len      = is_major ? GAUGE_TICK_LEN : (GAUGE_TICK_LEN - 3);

        int x1 = GAUGE_CX + iround(GAUGE_R * cosf(rad));
        int y1 = GAUGE_CY - iround(GAUGE_R * sinf(rad));
        int x2 = GAUGE_CX + iround((GAUGE_R - len) * cosf(rad));
        int y2 = GAUGE_CY - iround((GAUGE_R - len) * sinf(rad));

        if (x1 < 0 || x1 >= SCREEN_W || y1 < 0 || y1 >= SCREEN_H) continue;
        if (x2 < 0 || x2 >= SCREEN_W || y2 < 0 || y2 >= SCREEN_H) continue;
        OLED_DrawLine((uint8_t)x1, (uint8_t)y1,
                      (uint8_t)x2, (uint8_t)y2, OLED_COLOR_NORMAL);
    }

    /* 4. 指针：0 在最左，满量程在最右，单向扫 */
    float angle = (90.0f + GAUGE_SPAN)
                - (speed / (float)SPEED_MAX) * (2.0f * GAUGE_SPAN);
    DrawNeedle(GAUGE_CX, GAUGE_CY, NEEDLE_LEN, angle, OLED_COLOR_NORMAL);

    /* 5. 轴心 */
    OLED_DrawFilledRectangle(GAUGE_CX - 2, GAUGE_CY - 2, 5, 5,
                             OLED_COLOR_NORMAL);

    /* 6. 底部大字显示速度值（3 位定宽，居中） */
    char buf[8];
    snprintf(buf, sizeof(buf), "%3d", iround(speed));
    PrintStr(52, 46, buf, &afont16x8, OLED_COLOR_NORMAL);
}

/* ============ 页面绘制 ============ */

static void DrawDrivePage(void)
{
    DrawSpeedGauge((int)LV);

    /* 右上角小字保留 RH，方便调试 */
    char buf[12];
    snprintf(buf, sizeof(buf), "RH%+03d", (int)RH);
    PrintStr(92, 0, buf, &afont8x6, OLED_COLOR_NORMAL);
}

static void DrawTuningPage(void)
{
    char buf[24];
    const char *pid_names[]   = {"ANGLE", "SPEED", "TURN"};
    const char *param_names[] = {"Kp", "Ki", "Kd"};
    float values[3] = {display_kp, display_ki, display_kd};
    const uint8_t row_y[3] = {12, 26, 40};

    snprintf(buf, sizeof(buf), "%s - %s",
             pid_names[CurrPID], IsLocked ? "LOCK" : "SEL");
    {
        uint8_t h = afont8x6.h;
        uint8_t w = (uint8_t)strlen(buf) * afont8x6.w;
        uint8_t x = (w < SCREEN_W) ? (uint8_t)((SCREEN_W - w) / 2) : 0;
        OLED_DrawFilledRectangle(0, 0, SCREEN_W, h, OLED_COLOR_NORMAL);
        PrintStr(x, 0, buf, &afont8x6, OLED_COLOR_REVERSED);
    }

    for (int i = 0; i < 3; i++) {
        snprintf(buf, sizeof(buf), "%s:%8.2f", param_names[i], values[i]);
        if (i == CurrParam) {
            OLED_DrawFilledRectangle(0, row_y[i], SCREEN_W, 12,
                                     OLED_COLOR_NORMAL);
            PrintStr(3, row_y[i], buf, &afont12x6, OLED_COLOR_REVERSED);
        } else {
            PrintStr(3, row_y[i], buf, &afont12x6, OLED_COLOR_NORMAL);
        }
    }

    snprintf(buf, sizeof(buf), "Step:%.2f", StepSize);
    PrintStr(4, 55, buf, &afont8x6, OLED_COLOR_NORMAL);
}

/* ============ 任务入口 ============ */

void StartDisplayTask(void *argument)
{
    for (;;) {
        if (osMutexAcquire(OLEDMutexHandle, portMAX_DELAY) == osOK) {
            OLED_NewFrame();
            if (EditMode == 0)
                DrawDrivePage();
            else
                DrawTuningPage();
            OLED_ShowFrame();
            osMutexRelease(OLEDMutexHandle);
        }
        osDelay(50);
    }
}
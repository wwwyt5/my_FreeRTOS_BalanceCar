#ifndef __FMT_H
#define __FMT_H

#include <stdint.h>

/*
 * 轻量定点格式化工具
 * ----------------------------------------------------------------------------
 * 为什么要自己写？
 *   1. newlib-nano 打开 -u _printf_float 后，snprintf("%.2f") 会走
 *      _svfprintf_r -> _printf_float -> _dtoa_r -> malloc 这条链：
 *        - 栈消耗约 500 字节（FreeRTOS 任务栈不够会直接击穿）
 *        - _dtoa_r 内部调用 malloc，newlib 的 malloc 不是线程安全的，
 *          多任务同时 printf 浮点会踩烂堆 -> HardFault / 整机卡死
 *   2. 平衡车调试只需要 0~3 位小数，整数运算足够，且完全确定性。
 *
 * 用法：Fmt_Fixed(buf, sizeof(buf), 12.345f, 2)  ->  "12.35"
 *       Fmt_Fixed(buf, sizeof(buf), -0.4f, 1)     ->  "-0.4"
 *       返回值 = 写入的字符数（不含 '\0'），缓冲区不足时自动截断。
 */
uint16_t Fmt_Fixed(char *out, uint16_t size, float v, uint8_t dec);

#endif

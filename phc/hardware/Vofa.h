#ifndef __VOFA_H
#define __VOFA_H

#include "main.h"

/* ============================================================================
 * VOFA+ 上位机串口协议层（跑在 USART2 / JDY-33 蓝牙上）
 * ----------------------------------------------------------------------------
 * 数据方向：STM32 -> PC
 *   VOFA_USE_JUSTFLOAT = 0 : FireWater（文本 CSV，"a,b,c,d\n"）
 *                            VOFA+ 里 "数据解析" 选 FireWater，最容易排错
 *   VOFA_USE_JUSTFLOAT = 1 : JustFloat（二进制，float 小端 + 4 字节帧尾）
 *                            VOFA+ 里 "数据解析" 选 JustFloat，带宽最省
 *
 * 命令方向：PC -> STM32
 *   一律走文本（"kp=3.5"），与上行协议无关。带不带换行都能解析
 *   （命令解析状态机在 task_comm.c，静默 25ms 也视为一条命令结束）。
 *
 * 本模块只负责：USART2 收发 + 环形缓冲 + 组帧，不关心命令含义。
 * ==========================================================================*/

/* 0 = FireWater(文本)  1 = JustFloat(二进制) */
#ifndef VOFA_USE_JUSTFLOAT
#define VOFA_USE_JUSTFLOAT      0
#endif

/* 是否把同一份波形数据同时镜像到 USART1(PA9)，方便接 USB-TTL 单独验证
 * 排雷时非常有用：如果 USB-TTL 能看到波形而蓝牙没有，问题就在蓝牙链路 */
#ifndef VOFA_MIRROR_USART1
#define VOFA_MIRROR_USART1      1
#endif

#define VOFA_TX_BUF_SIZE        128U        /* 单帧最大字节数 */
#define VOFA_RX_BUF_SIZE        256U        /* 接收环形缓冲，必须是 2 的幂 */
#define VOFA_MAX_CHANNELS       8U          /* 单帧最多通道数 */

/* 发送周期：波特率 >= 57600 用 20ms(50Hz)，9600 用 50ms(20Hz)
 * Vofa_Init() 会根据 huart2 实际配置的波特率自动选择 */
#define VOFA_TX_PERIOD_MS_HIGH  20U
#define VOFA_TX_PERIOD_MS_LOW   50U

/* ---------------- 初始化 / 周期发送 ---------------- */
void     Vofa_Init(void);
uint32_t Vofa_GetTxPeriodMs(void);
void     Vofa_SendChannels(const float *ch, uint8_t n);

/* ---------------- 接收：按字节取（命令解析在 task_comm.c） ---------------- */
uint8_t  Vofa_ReadByte(uint8_t *out);   /* 1 = 取到一个字节，0 = 缓冲空 */
uint16_t Vofa_RxAvailable(void);        /* 缓冲里还有多少字节未取 */
void     Vofa_FlushRx(void);

/* ---------------- 中断回调（由 task_comm.c 的 HAL 回调转调） ---------------- */
void     Vofa_RxCpltCallback(void);
void     Vofa_ErrorCallback(void);
/* 任务里每周期调用：万一下行接收因 HAL 锁/错误没挂上，这里自动补挂 */
void     Vofa_RxReArm(void);

/* ---------------- 运行计数（OLED 上显示，用来判断链路死没死） ---------------- */
extern volatile uint32_t Vofa_TxCount;      /* 成功发出的帧数           */
extern volatile uint32_t Vofa_RxCount;      /* USART2 收到的字节数      */
extern volatile uint32_t Vofa_CmdCount;     /* 解析出的完整命令条数     */
extern volatile uint32_t Vofa_TxDropCount;  /* 上一帧没发完导致丢帧次数 */

#endif

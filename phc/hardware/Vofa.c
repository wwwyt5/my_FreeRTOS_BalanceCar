#include "Vofa.h"
#include "fmt.h"
#include "usart.h"
#include <string.h>

/* USART2 = 蓝牙 JDY-33；USART1 = 可选镜像输出 */
extern UART_HandleTypeDef huart2;
extern UART_HandleTypeDef huart1;

/* JustFloat 帧尾：0x00 0x00 0x80 0x7F（float +Inf 的小端字节序，官方文档确认） */
#define VOFA_JUSTFLOAT_TAIL0   0x00U
#define VOFA_JUSTFLOAT_TAIL1   0x00U
#define VOFA_JUSTFLOAT_TAIL2   0x80U
#define VOFA_JUSTFLOAT_TAIL3   0x7FU

static uint8_t  s_rxByte;
static volatile uint8_t  s_rxRing[VOFA_RX_BUF_SIZE];
static volatile uint16_t s_rxHead = 0U;
static volatile uint16_t s_rxTail = 0U;

static char s_txBuf[VOFA_TX_BUF_SIZE];
#if VOFA_MIRROR_USART1
static char s_txBufUart1[VOFA_TX_BUF_SIZE];
#endif

volatile uint32_t Vofa_TxCount     = 0U;
volatile uint32_t Vofa_RxCount     = 0U;
volatile uint32_t Vofa_CmdCount    = 0U;
volatile uint32_t Vofa_TxDropCount = 0U;

static uint32_t s_txPeriodMs = VOFA_TX_PERIOD_MS_LOW;

/* ========================================================================== */
/* 组帧                                                                       */
/* ========================================================================== */
static uint16_t Vofa_BuildFrame(const float *ch, uint8_t n)
{
    uint16_t len = 0U;
    uint8_t  i;

#if VOFA_USE_JUSTFLOAT
    /* JustFloat：n 个 float（小端） + 4 字节帧尾 */
    for (i = 0U; i < n; i++)
    {
        if ((uint16_t)(len + 4U) > VOFA_TX_BUF_SIZE)
        {
            return 0U;
        }
        (void)memcpy(&s_txBuf[len], &ch[i], sizeof(float));
        len = (uint16_t)(len + 4U);
    }
    if ((uint16_t)(len + 4U) > VOFA_TX_BUF_SIZE)
    {
        return 0U;
    }
    s_txBuf[len++] = (char)VOFA_JUSTFLOAT_TAIL0;
    s_txBuf[len++] = (char)VOFA_JUSTFLOAT_TAIL1;
    s_txBuf[len++] = (char)VOFA_JUSTFLOAT_TAIL2;
    s_txBuf[len++] = (char)VOFA_JUSTFLOAT_TAIL3;
#else
    /* FireWater：逗号分隔的文本，每帧必须以 '\n' 结束（官方文档要求） */
    for (i = 0U; i < n; i++)
    {
        if ((uint16_t)(len + 2U) >= VOFA_TX_BUF_SIZE)
        {
            return 0U;
        }
        if (i != 0U)
        {
            s_txBuf[len++] = ',';
        }
        len = (uint16_t)(len + Fmt_Fixed(&s_txBuf[len],
                                         (uint16_t)(VOFA_TX_BUF_SIZE - len),
                                         ch[i], 2U));
    }
    if ((uint16_t)(len + 1U) >= VOFA_TX_BUF_SIZE)
    {
        return 0U;
    }
    s_txBuf[len++] = '\n';
#endif
    return len;
}

/* 非阻塞发送：上一帧还没发完就整帧丢弃，保证每帧都是完整帧，不阻塞任务 */
static uint8_t Vofa_SendOnce(UART_HandleTypeDef *huart, const char *buf, uint16_t len)
{
    if (huart->gState == HAL_UART_STATE_BUSY_TX)
    {
        return 0U;
    }
    if (HAL_UART_Transmit_IT(huart, (const uint8_t *)buf, len) != HAL_OK)
    {
        /* 上一次传输异常（超时/错误）会把 gState 卡在非 READY，这里软恢复一次，
         * 否则蓝牙会一直发不出数据 */
        if (huart->gState != HAL_UART_STATE_BUSY_TX)
        {
            huart->gState = HAL_UART_STATE_READY;
        }
        return 0U;
    }
    return 1U;
}

/* ========================================================================== */
/* 对外接口                                                                   */
/* ========================================================================== */
void Vofa_Init(void)
{
    s_rxHead = 0U;
    s_rxTail = 0U;

    /* 9600 下 20Hz 已经是上限；高波特率可以跑 50Hz。
     * 注意：修改波特率要同步改 JDY-33 的 AT 配置，见 VOFA调试指南.md */
    if (huart2.Init.BaudRate >= 57600U)
    {
        s_txPeriodMs = VOFA_TX_PERIOD_MS_HIGH;
    }
    else
    {
        s_txPeriodMs = VOFA_TX_PERIOD_MS_LOW;
    }

    (void)HAL_UART_Receive_IT(&huart2, &s_rxByte, 1U);
}

uint32_t Vofa_GetTxPeriodMs(void)
{
    return s_txPeriodMs;
}

void Vofa_SendChannels(const float *ch, uint8_t n)
{
    uint16_t len;

    if ((ch == 0) || (n == 0U) || (n > VOFA_MAX_CHANNELS))
    {
        return;
    }

    /* 先判断上一帧是否发完，再写 s_txBuf。
     * 顺序不能反：HAL_UART_Transmit_IT 是异步的，发送期间还在读这块缓冲 */
    if (huart2.gState == HAL_UART_STATE_BUSY_TX)
    {
        Vofa_TxDropCount++;
        return;
    }

    len = Vofa_BuildFrame(ch, n);
    if (len == 0U)
    {
        return;
    }

    if (Vofa_SendOnce(&huart2, s_txBuf, len) != 0U)
    {
        Vofa_TxCount++;
    }
    else
    {
        Vofa_TxDropCount++;
    }

#if VOFA_MIRROR_USART1
    /* 镜像到 USART1(PA9/115200)，接 USB-TTL 就能同时看一份波形。
     * 用独立缓冲：huart1 可能比 huart2 慢，不能和它共用 s_txBuf */
    if (huart1.gState == HAL_UART_STATE_READY)
    {
        (void)memcpy(s_txBufUart1, s_txBuf, len);
        (void)Vofa_SendOnce(&huart1, s_txBufUart1, len);
    }
#endif
}

uint8_t Vofa_ReadByte(uint8_t *out)
{
    if (s_rxTail == s_rxHead)
    {
        return 0U;
    }
    *out = s_rxRing[s_rxTail];
    s_rxTail = (uint16_t)((s_rxTail + 1U) & (VOFA_RX_BUF_SIZE - 1U));
    return 1U;
}

uint16_t Vofa_RxAvailable(void)
{
    return (uint16_t)((s_rxHead + VOFA_RX_BUF_SIZE - s_rxTail) & (VOFA_RX_BUF_SIZE - 1U));
}

void Vofa_FlushRx(void)
{
    s_rxTail = s_rxHead;
}

/* ========================================================================== */
/* 中断回调                                                                   */
/* ========================================================================== */
void Vofa_RxCpltCallback(void)
{
    uint16_t next = (uint16_t)((s_rxHead + 1U) & (VOFA_RX_BUF_SIZE - 1U));

    Vofa_RxCount++;

    if (next != s_rxTail)   /* 缓冲区满则丢字节，但绝不能阻塞中断 */
    {
        s_rxRing[s_rxHead] = s_rxByte;
        s_rxHead = next;
    }

    /* 必须重新挂接收，否则只能收一个字节 */
    (void)HAL_UART_Receive_IT(&huart2, &s_rxByte, 1U);
}

void Vofa_ErrorCallback(void)
{
    /* 蓝牙掉电/热插拔/波特率不匹配时容易出 ORE(溢出) 等错误。
     * HAL 默认只回调一次并结束接收，如果不在这里重新挂接收，串口就"永久失聪"了 */
    __HAL_UART_CLEAR_OREFLAG(&huart2);
    __HAL_UART_CLEAR_NEFLAG(&huart2);
    __HAL_UART_CLEAR_FEFLAG(&huart2);
    __HAL_UART_CLEAR_PEFLAG(&huart2);

    huart2.ErrorCode = HAL_UART_ERROR_NONE;
    huart2.RxState   = HAL_UART_STATE_READY;
    (void)HAL_UART_Receive_IT(&huart2, &s_rxByte, 1U);
}

/* 看门狗式补挂接收：
 * HAL_UART_Receive_IT 内部有 __HAL_LOCK，极端情况下（正好和任务里的
 * HAL_UART_Transmit_IT 抢锁）会返回 HAL_BUSY 并且把 RXNE 中断关掉，
 * 之后蓝牙就再也收不到数据。任务里每周期调用一次本函数，发现接收没挂上就补挂。
 * 开销只有一次状态判断，顺便把偶发的 ORE/FE/NE 也恢复掉。 */
void Vofa_RxReArm(void)
{
    if (huart2.RxState == HAL_UART_STATE_BUSY_RX)
    {
        return;
    }
    huart2.ErrorCode = HAL_UART_ERROR_NONE;
    huart2.RxState   = HAL_UART_STATE_READY;
    (void)HAL_UART_Receive_IT(&huart2, &s_rxByte, 1U);
}

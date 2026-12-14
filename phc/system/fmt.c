#include "fmt.h"

/* 10^0 ~ 10^3 */
static const uint32_t s_pow10[4] = { 1U, 10U, 100U, 1000U };

uint16_t Fmt_Fixed(char *out, uint16_t size, float v, uint8_t dec)
{
    uint16_t p = 0U;
    uint32_t ip;
    uint32_t fp;
    int32_t  n;
    char     tmp[12];
    uint8_t  t = 0U;
    uint8_t  i;

    if ((out == 0) || (size < 2U))
    {
        return 0U;
    }
    if (dec > 3U)
    {
        dec = 3U;
    }

    /* NaN 保护：v != v 只对 NaN 成立 */
    if (v != v)
    {
        v = 0.0f;
    }
    /* 饱和：避免乘 10^dec 后溢出 int32 */
    if (v > 99999.0f)
    {
        v = 99999.0f;
    }
    else if (v < -99999.0f)
    {
        v = -99999.0f;
    }

    n = (int32_t)(v * (float)s_pow10[dec] + ((v >= 0.0f) ? 0.5f : -0.5f));
    if (n < 0)
    {
        out[p++] = '-';
        n = -n;
    }

    ip = (uint32_t)n / s_pow10[dec];
    fp = (uint32_t)n % s_pow10[dec];

    /* 整数部分：先逆序放到 tmp，再正序搬出来 */
    if (ip == 0U)
    {
        tmp[t++] = '0';
    }
    while ((ip != 0U) && (t < sizeof(tmp)))
    {
        tmp[t++] = (char)('0' + (uint8_t)(ip % 10U));
        ip /= 10U;
    }
    while ((t > 0U) && ((uint16_t)(p + 1U) < size))
    {
        out[p++] = tmp[--t];
    }

    /* 小数部分 */
    if (dec != 0U)
    {
        if ((uint16_t)(p + 1U) < size)
        {
            out[p++] = '.';
        }
        for (i = 0U; i < dec; i++)
        {
            uint32_t div = s_pow10[dec - 1U - i];
            uint8_t  d   = (uint8_t)((fp / div) % 10U);
            if ((uint16_t)(p + 1U) < size)
            {
                out[p++] = (char)('0' + d);
            }
        }
    }

    out[p] = '\0';
    return p;
}

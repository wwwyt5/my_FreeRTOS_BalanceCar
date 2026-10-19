#include "diag.h"
#include "oled.h"
#include <stdio.h>
#include <string.h>

void ShowI2CError(const char *devName, uint8_t id)
{
    char nameBuf[9];          /* 8 字符 + '\0'，font16x16 一行最多 8 字符 */
    char buf[24];

    /* devName 超过 8 字符时截断，防止超出 128 像素被截断显示乱码 */
    strncpy(nameBuf, devName, 8);
    nameBuf[8] = '\0';        /* strncpy 源串 >=8 时不补 '\0'，必须手动补 */

    OLED_NewFrame();

    /* 第 1 行 y=0：设备名 */
    OLED_PrintString(0,  0, nameBuf,   &font16x16, OLED_COLOR_NORMAL);

    /* 第 2 行 y=16：错误标题（7 字符，OK） */
    OLED_PrintString(0, 16, "I2C ERR", &font16x16, OLED_COLOR_NORMAL);

    /* 第 3 行 y=32：ID 值（"ID:FF" 5 字符，OK） */
    sprintf(buf, "ID:%02X", id);
    OLED_PrintString(0, 32, buf,       &font16x16, OLED_COLOR_NORMAL);

    /* 第 4 行 y=48：线索，必须 <=8 字符 */
    if (id == 0xFF || id == 0x00)
        OLED_PrintString(0, 48, "Wire Err", &font16x16, OLED_COLOR_NORMAL);  /* 8 字符，刚好 */
    else
        OLED_PrintString(0, 48, "Unknown",  &font16x16, OLED_COLOR_NORMAL);  /* 7 字符，OK */

    OLED_ShowFrame();
}

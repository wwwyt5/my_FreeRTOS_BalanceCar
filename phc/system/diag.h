#ifndef __DIAG_H
#define __DIAG_H

#include "main.h"
#include <stdint.h>

/* 通用 I2C 错误显示 */
void ShowI2CError(const char *devName, uint8_t id);

/* 以后可扩展：通用信息页、日志页等 */
// void ShowInfoPage(const char *title, const char *line1, const char *line2);

#endif
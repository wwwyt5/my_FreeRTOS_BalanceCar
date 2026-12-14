#ifndef __AD_H
#define __AD_H

#include <stdint.h>

void AD_Init(void);
uint16_t AD_GetValue(uint32_t ADC_Channel);

#endif

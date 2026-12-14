#include "main.h"                  //HAL库设备头文件
#include "adc.h"                   //ADC句柄hadc1
#include "AD.h"

/**
  * 函    数：ADC初始化函数
  * 参    数：无
  * 返 回 值：无
  * 说    明：由于 CubeMX 已经生成了 MX_ADC1_Init() 完成了底层时钟、引脚和基础模式配置，
  *           这里只需要调用 HAL 库的 ADC 自校准函数即可。
  */
void AD_Init(void)
{
	/*ADC1已由CubeMX的MX_ADC1_Init完成配置：*/
	/*独立模式、单次转换、软件触发、右对齐、12位分辨率、ADC时钟12MHz（PCLK2的6分频）*/
	
	/*执行ADC自校准，提高转换精度（对应标准库的ADC_ResetCalibration/ADC_StartCalibration）*/
	HAL_ADCEx_Calibration_Start(&hadc1);
}

/**
  * 函    数：获取指定 ADC 通道的值
  * 参    数：ADC_Channel 要读取的通道（如 ADC_CHANNEL_0, ADC_CHANNEL_1 等）
  * 返 回 值：12位ADC转换结果（范围：0 ~ 4095）
  * 说    明：因为 CubeMX 中只配置了通道0，且关闭了扫描模式（Scan Mode Disabled），
  *           所以在轮询读取不同通道时，必须每次手动重新配置通道。
  */
uint16_t AD_GetValue(uint32_t ADC_Channel)
{
	ADC_ChannelConfTypeDef sConfig = {0};
	uint16_t Value;
	
	/*配置指定通道为规则组第1个转换，采样时间55.5周期（对应标准库的ADC_SampleTime_55Cycles5）*/
	sConfig.Channel = ADC_Channel;
	sConfig.Rank = ADC_REGULAR_RANK_1;
	sConfig.SamplingTime = ADC_SAMPLETIME_55CYCLES_5;
	HAL_ADC_ConfigChannel(&hadc1, &sConfig);
	
	/*软件触发一次转换，阻塞等待转换完成后读取结果（对应标准库的轮询EOC标志）*/
	HAL_ADC_Start(&hadc1);
	HAL_ADC_PollForConversion(&hadc1, 10);
	Value = (uint16_t)HAL_ADC_GetValue(&hadc1);
	HAL_ADC_Stop(&hadc1);
	
	return Value;
}

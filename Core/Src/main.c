/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "i2c.h"
#include "tim.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "key.h"
#include "oled.h"
#include "led.h"
#include "timer.h"
#include "string.h"
#include "stdio.h"
#include "MPU6050.h"
#include "diag.h"
#include "tb6612.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
char event_str[32] = "None";
int16_t ax, ay, az, gx, gy, gz;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_TIM1_Init();
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */
  HAL_Delay(20);
  OLED_Init();
  LED_Off();
  Key_Init();
  Timer_Init();
  MPU6050_Init();
  TB6612_Init(ALL);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  uint8_t id = MPU6050_GetID();
  if (id != 0x68 && id != 0x70 && id != 0x71 && id != 0x73)
  {
    ShowI2CError("MPU6050", id);
    while (1);
  }

  /* ---- 运行状态 ---- */
  char    buf[24];
  const   uint8_t MOTOR_SPEED = 60;  /* 测试速度 60%，可自行修改 */


  while (1)
  {
    /* -------- 按键 1：按住左轮正转，松开滑停 -------- */
    if (Key_GetLevel(KEY_1))
      TB6612_Forward(ONLY_A, MOTOR_SPEED);
    else
      TB6612_Coast(ONLY_A);

    /* -------- 按键 2：按住右轮正转，松开滑停 -------- */
    if (Key_GetLevel(KEY_2))
      TB6612_Forward(ONLY_B, MOTOR_SPEED);
    else
      TB6612_Coast(ONLY_B);

    /* -------- 按键 4：按住急停（刹车，强制停住） -------- */
    if (Key_GetLevel(KEY_4))
      TB6612_Brake(ALL);

    /* -------- OLED 刷新 -------- */
    OLED_NewFrame();

    sprintf(buf, "L:%s", Key_GetLevel(KEY_1) ? "RUN" : "STP");
    OLED_PrintString(0,  0, buf, &font16x16, OLED_COLOR_NORMAL);
    sprintf(buf, "R:%s", Key_GetLevel(KEY_2) ? "RUN" : "STP");
    OLED_PrintString(64, 0, buf, &font16x16, OLED_COLOR_NORMAL);

    sprintf(buf, "Spd:%d%%", MOTOR_SPEED);
    OLED_PrintString(0, 16, buf, &font16x16, OLED_COLOR_NORMAL);

    OLED_PrintString(0, 32, "Hold K1/K2 to run", &font16x16, OLED_COLOR_NORMAL);

    sprintf(buf, "T:%lu", (unsigned long)HAL_GetTick());
    OLED_PrintString(0, 48, buf, &font16x16, OLED_COLOR_NORMAL);

    OLED_ShowFrame();
    HAL_Delay(50);
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

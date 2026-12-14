/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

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
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
/* Definitions for ControlTask */
osThreadId_t ControlTaskHandle;
const osThreadAttr_t ControlTask_attributes = {
  .name = "ControlTask",
  .stack_size = 192 * 4,
  .priority = (osPriority_t) osPriorityHigh,
};
/* Definitions for SpeedTask */
osThreadId_t SpeedTaskHandle;
const osThreadAttr_t SpeedTask_attributes = {
  .name = "SpeedTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal,
};
/* Definitions for CommTask */
osThreadId_t CommTaskHandle;
const osThreadAttr_t CommTask_attributes = {
  .name = "CommTask",
  /* ★ 原来是 128 字(512B)，只够跑空循环。
   * 串口收发 + 命令解析 + HAL 回调的调用链在 -O0 下实测要 ~400B，
   * 512B 会静默击穿堆栈（踩烂 FreeRTOS 堆 -> 整机卡死）。这里给到 1KB。 */
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for DisplayTask */
osThreadId_t DisplayTaskHandle;
const osThreadAttr_t DisplayTask_attributes = {
  .name = "DisplayTask",
  .stack_size = 384 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for KeyTask */
osThreadId_t KeyTaskHandle;
const osThreadAttr_t KeyTask_attributes = {
  .name = "KeyTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityLow1,
};
/* Definitions for QueueRemote */
osMessageQueueId_t QueueRemoteHandle;
const osMessageQueueAttr_t QueueRemote_attributes = {
  .name = "QueueRemote"
};
/* Definitions for MutexPID */
osMutexId_t MutexPIDHandle;
const osMutexAttr_t MutexPID_attributes = {
  .name = "MutexPID"
};
/* Definitions for SemControl */
osSemaphoreId_t SemControlHandle;
const osSemaphoreAttr_t SemControl_attributes = {
  .name = "SemControl"
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
extern void RemoteTask_Create(void);    /* app/task_remote.c：NRF24L01 手柄遥控任务 */
/* USER CODE END FunctionPrototypes */

void StartControlTask(void *argument);
extern void StartSpeedTask(void *argument);
extern void StartCommTask(void *argument);
extern void StartDisplayTask(void *argument);
extern void StartKeyTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */
  /* Create the mutex(es) */
  /* creation of MutexPID */
  MutexPIDHandle = osMutexNew(&MutexPID_attributes);

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* Create the semaphores(s) */
  /* creation of SemControl */
  SemControlHandle = osSemaphoreNew(1, 1, &SemControl_attributes);

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* Create the queue(s) */
  /* creation of QueueRemote */
  QueueRemoteHandle = osMessageQueueNew (5, 12, &QueueRemote_attributes);

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of ControlTask */
  ControlTaskHandle = osThreadNew(StartControlTask, NULL, &ControlTask_attributes);

  /* creation of SpeedTask */
  /* ★ 速度环任务（app/task_speed.c）：50ms 采样编码器，输出目标角度给直立环 */
  SpeedTaskHandle = osThreadNew(StartSpeedTask, NULL, &SpeedTask_attributes);

  /* creation of CommTask */
  CommTaskHandle = osThreadNew(StartCommTask, NULL, &CommTask_attributes);

  /* creation of DisplayTask */
  DisplayTaskHandle = osThreadNew(StartDisplayTask, NULL, &DisplayTask_attributes);

  /* creation of KeyTask */
  KeyTaskHandle = osThreadNew(StartKeyTask, NULL, &KeyTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* NRF24L01 手柄遥控任务（没有在 CubeMX 里建，手工创建，放在 USER CODE 区防丢） */
  RemoteTask_Create();
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartControlTask */
/**
  * @brief  Function implementing the ControlTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartControlTask */
__weak void StartControlTask(void *argument)
{
  /* USER CODE BEGIN StartControlTask */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END StartControlTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/**
 * @brief FreeRTOS 栈溢出钩子
 * @note  在 FreeRTOSConfig.h 里打开 configCHECK_FOR_STACK_OVERFLOW=1 后生效。
 *        一旦触发：PC13 上的 LED 会 5Hz 快闪（区别于正常的 1Hz 心跳），
 *        现场马上能区分"任务栈不够"还是"蓝牙/硬件坏了"。
 */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
  volatile uint32_t i;
  (void)xTask;
  (void)pcTaskName;
  /* 注意：这里可能处在 PendSV/SysTick 上下文，绝对不能用 HAL_Delay()，
   * 因为 TIM1 的优先级同样是 15，同等优先级不能抢占，会直接死等 */
  for (;;)
  {
    HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
    for (i = 0U; i < 800000U; i++)
    {
      __NOP();
    }
  }
}

/* USER CODE END Application */


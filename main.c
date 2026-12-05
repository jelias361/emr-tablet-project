/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef struct
{
  uint16_t x[12];
  uint16_t y[9];
  uint8_t valid;
} ScanFrame_t;

typedef struct
{
  int16_t x;
  int16_t y;
  uint16_t strength;
  uint8_t pen_present;
  uint8_t valid;
} PositionFrame_t;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define FULL_TABLET 0  /* 0: isolated one-MUX bench test; 1: verified tablet */
#define X_COILS 12
#define Y_COILS 9
#define PEN_THRESHOLD 150  /* Provisional; measure the actual noise floor */

#define ADC_DONE  1U
#define ADC_ERROR 2U

#if FULL_TABLET
/* Set these labels in CubeMX and confirm EXCITER_AF in main.h.
   Verify the receiver bias/control signals before enabling this mode. */
#if !defined(MUX_E0_N_Pin) || !defined(MUX_E1_N_Pin) || !defined(MUX_E2_N_Pin) || \
    !defined(EXCITER_Pin) || !defined(EXCITER_AF)
#error Configure three MUX enables and the TIM16 EXCITER pin/AF first
#endif
#endif

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;

TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim16;

UART_HandleTypeDef huart2;

/* Definitions for AcqTask */
osThreadId_t AcqTaskHandle;
const osThreadAttr_t AcqTask_attributes = {
  .name = "AcqTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityHigh,
};
/* Definitions for PosTask */
osThreadId_t PosTaskHandle;
const osThreadAttr_t PosTask_attributes = {
  .name = "PosTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for CommTask */
osThreadId_t CommTaskHandle;
const osThreadAttr_t CommTask_attributes = {
  .name = "CommTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for SampleQueue */
osMessageQueueId_t SampleQueueHandle;
const osMessageQueueAttr_t SampleQueue_attributes = {
  .name = "SampleQueue"
};
/* Definitions for PositionQueue */
osMessageQueueId_t PositionQueueHandle;
const osMessageQueueAttr_t PositionQueue_attributes = {
  .name = "PositionQueue"
};
/* USER CODE BEGIN PV */
static uint32_t adcValue;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_ADC1_Init(void);
static void MX_TIM2_Init(void);
static void MX_TIM16_Init(void);
static void MX_USART2_UART_Init(void);
void StartDefaultTask(void *argument);
void StartTask02(void *argument);
void StartTask03(void *argument);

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
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_TIM2_Init();
  MX_TIM16_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  if (HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED) != HAL_OK)
  {
    Error_Handler();
  }

  /* TIM2: 1 us per count, free running for short delays. */
  __HAL_TIM_SET_AUTORELOAD(&htim2, 0xFFFFFFFFU);
  if (HAL_TIM_Base_Start(&htim2) != HAL_OK)
  {
    Error_Handler();
  }

  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* Create the queue(s) */
  /* creation of SampleQueue */
  SampleQueueHandle = osMessageQueueNew (4, sizeof(ScanFrame_t), &SampleQueue_attributes);

  /* creation of PositionQueue */
  PositionQueueHandle = osMessageQueueNew (4, sizeof(PositionFrame_t), &PositionQueue_attributes);

  /* USER CODE BEGIN RTOS_QUEUES */
  if (SampleQueueHandle == NULL || PositionQueueHandle == NULL)
  {
    Error_Handler();
  }
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of AcqTask */
  AcqTaskHandle = osThreadNew(StartDefaultTask, NULL, &AcqTask_attributes);

  /* creation of PosTask */
  PosTaskHandle = osThreadNew(StartTask02, NULL, &PosTask_attributes);

  /* creation of CommTask */
  CommTaskHandle = osThreadNew(StartTask03, NULL, &CommTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  if (AcqTaskHandle == NULL || PosTaskHandle == NULL || CommTaskHandle == NULL)
  {
    Error_Handler();
  }
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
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

  /** Configure the main internal regulator output voltage
  */
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_MSI;
  RCC_OscInitStruct.MSIState = RCC_MSI_ON;
  RCC_OscInitStruct.MSICalibrationValue = 0;
  RCC_OscInitStruct.MSIClockRange = RCC_MSIRANGE_6;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_MSI;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 40;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV7;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_MultiModeTypeDef multimode = {0};
  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Common config
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  hadc1.Init.LowPowerAutoWait = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.Overrun = ADC_OVR_DATA_PRESERVED;
  hadc1.Init.OversamplingMode = DISABLE;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure the ADC multi-mode
  */
  multimode.Mode = ADC_MODE_INDEPENDENT;
  if (HAL_ADCEx_MultiModeConfigChannel(&hadc1, &multimode) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_5;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_47CYCLES_5;
  sConfig.SingleDiff = ADC_SINGLE_ENDED;
  sConfig.OffsetNumber = ADC_OFFSET_NONE;
  sConfig.Offset = 0;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 79;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 99;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief TIM16 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM16_Init(void)
{

  /* USER CODE BEGIN TIM16_Init 0 */

  /* USER CODE END TIM16_Init 0 */

  TIM_OC_InitTypeDef sConfigOC = {0};
  TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};

  /* USER CODE BEGIN TIM16_Init 1 */

  /* USER CODE END TIM16_Init 1 */
  htim16.Instance = TIM16;
  htim16.Init.Prescaler = 0;
  htim16.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim16.Init.Period = 106;
  htim16.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim16.Init.RepetitionCounter = 49;
  htim16.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim16) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_Init(&htim16) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_OnePulse_Init(&htim16, TIM_OPMODE_SINGLE) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 53;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  sConfigOC.OCIdleState = TIM_OCIDLESTATE_RESET;
  sConfigOC.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(&htim16, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  sBreakDeadTimeConfig.OffStateRunMode = TIM_OSSR_DISABLE;
  sBreakDeadTimeConfig.OffStateIDLEMode = TIM_OSSI_DISABLE;
  sBreakDeadTimeConfig.LockLevel = TIM_LOCKLEVEL_OFF;
  sBreakDeadTimeConfig.DeadTime = 0;
  sBreakDeadTimeConfig.BreakState = TIM_BREAK_DISABLE;
  sBreakDeadTimeConfig.BreakPolarity = TIM_BREAKPOLARITY_HIGH;
  sBreakDeadTimeConfig.AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE;
  if (HAL_TIMEx_ConfigBreakDeadTime(&htim16, &sBreakDeadTimeConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM16_Init 2 */

  /* USER CODE END TIM16_Init 2 */
  HAL_TIM_MspPostInit(&htim16);

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Channel1_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Channel1_IRQn, 6, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel1_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(DISCHARGE_GPIO_Port, DISCHARGE_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(MUX_EN_N_GPIO_Port, MUX_EN_N_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, MUX_S2_Pin|MUX_S0_Pin|MUX_S1_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : DISCHARGE_Pin */
  GPIO_InitStruct.Pin = DISCHARGE_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(DISCHARGE_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : MUX_EN_N_Pin */
  GPIO_InitStruct.Pin = MUX_EN_N_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(MUX_EN_N_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : MUX_S2_Pin MUX_S0_Pin MUX_S1_Pin */
  GPIO_InitStruct.Pin = MUX_S2_Pin|MUX_S0_Pin|MUX_S1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc->Instance == ADC1)
  {
    osThreadFlagsSet(AcqTaskHandle, ADC_DONE);
  }
}

void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc->Instance == ADC1)
  {
    osThreadFlagsSet(AcqTaskHandle, ADC_ERROR);
  }
}

static void DelayUs(uint32_t us)
{
  uint32_t start = __HAL_TIM_GET_COUNTER(&htim2);
  while ((uint32_t)(__HAL_TIM_GET_COUNTER(&htim2) - start) < us)
  {
  }
}

/* CODE 1: select coil. Original discrete SST channel mapping in full mode. */
static void DisableMux(void)
{
#if FULL_TABLET
  HAL_GPIO_WritePin(MUX_E0_N_GPIO_Port, MUX_E0_N_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(MUX_E1_N_GPIO_Port, MUX_E1_N_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(MUX_E2_N_GPIO_Port, MUX_E2_N_Pin, GPIO_PIN_SET);
#else
  HAL_GPIO_WritePin(MUX_EN_N_GPIO_Port, MUX_EN_N_Pin, GPIO_PIN_SET);
#endif
}

static void SelectCoil(uint8_t index, uint8_t xAxis)
{
  uint8_t channel = index;
#if FULL_TABLET
  /* Each pair is {MUX number, address}. Mapping: upstream Patchouli SST. */
  static const uint8_t xMap[12][2] = {
    {2,4}, {2,6}, {2,7}, {2,5}, {1,3}, {1,0},
    {1,1}, {1,4}, {1,7}, {0,0}, {0,4}, {0,5}
  };
  static const uint8_t yMap[9][2] = {
    {0,7}, {0,6}, {0,1}, {0,2}, {1,6},
    {2,3}, {2,0}, {2,1}, {2,2}
  };
  const uint8_t *coil = xAxis ? xMap[index] : yMap[index];
  uint8_t mux = coil[0];
  channel = coil[1];
#else
  (void)xAxis;
#endif

  DisableMux();
  HAL_GPIO_WritePin(GPIOB, MUX_S0_Pin, (channel & 1U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, MUX_S1_Pin, (channel & 2U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, MUX_S2_Pin, (channel & 4U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
#if FULL_TABLET
  if (mux == 0)
    HAL_GPIO_WritePin(MUX_E0_N_GPIO_Port, MUX_E0_N_Pin, GPIO_PIN_RESET);
  else if (mux == 1)
    HAL_GPIO_WritePin(MUX_E1_N_GPIO_Port, MUX_E1_N_Pin, GPIO_PIN_RESET);
  else
    HAL_GPIO_WritePin(MUX_E2_N_GPIO_Port, MUX_E2_N_Pin, GPIO_PIN_RESET);
#else
  HAL_GPIO_WritePin(MUX_EN_N_GPIO_Port, MUX_EN_N_Pin, GPIO_PIN_RESET);
#endif
  DelayUs(2);  /* Initial settling time; verify on scope. */
}

#if FULL_TABLET
static void ExciterMode(uint32_t mode)
{
  GPIO_InitTypeDef gpio = {0};
  gpio.Pin = EXCITER_Pin;
  gpio.Mode = mode;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  gpio.Alternate = EXCITER_AF;
  HAL_GPIO_Init(EXCITER_GPIO_Port, &gpio);
}
#endif

/* CODE 2: TIM16 generates the 50-cycle excitation burst. */
static uint8_t Excite(void)
{
  __HAL_TIM_SET_COUNTER(&htim16, 0);
  htim16.Instance->EGR = TIM_EGR_UG;
  __HAL_TIM_CLEAR_FLAG(&htim16, TIM_FLAG_UPDATE);
#if FULL_TABLET
  ExciterMode(GPIO_MODE_AF_PP);
#endif
  if (HAL_TIM_PWM_Start(&htim16, TIM_CHANNEL_1) != HAL_OK)
  {
#if FULL_TABLET
    ExciterMode(GPIO_MODE_INPUT);
#endif
    return 0;
  }

  uint32_t start = __HAL_TIM_GET_COUNTER(&htim2);
  while ((htim16.Instance->CR1 & TIM_CR1_CEN) != 0U)
  {
    if ((uint32_t)(__HAL_TIM_GET_COUNTER(&htim2) - start) > 150U)
    {
      break;
    }
  }
  uint8_t complete = ((htim16.Instance->CR1 & TIM_CR1_CEN) == 0U);
#if FULL_TABLET
  /* Release the actual transmitter pin before opening the integrator. */
  ExciterMode(GPIO_MODE_INPUT);
#endif
  if (HAL_TIM_PWM_Stop(&htim16, TIM_CHANNEL_1) != HAL_OK)
  {
    return 0;
  }
  return complete;
}

/* CODE 3: read one integrated receiver measurement through ADC/DMA. */
static uint8_t ReadADC(uint16_t *sample)
{
  osThreadFlagsClear(ADC_DONE | ADC_ERROR);
  adcValue = 0;
  if (HAL_ADC_Start_DMA(&hadc1, &adcValue, 1) != HAL_OK)
  {
    return 0;
  }

  uint32_t flags = osThreadFlagsWait(ADC_DONE | ADC_ERROR, osFlagsWaitAny, 2);
  HAL_StatusTypeDef status = HAL_ADC_Stop_DMA(&hadc1);
  if ((flags & osFlagsError) || (flags & ADC_ERROR) ||
      !(flags & ADC_DONE) || status != HAL_OK)
  {
    return 0;
  }
  *sample = (uint16_t)(adcValue & 0x0FFFU);
  return 1;
}

static uint8_t TakeSample(uint8_t index, uint8_t xAxis, uint16_t *sample)
{
  HAL_GPIO_WritePin(DISCHARGE_GPIO_Port, DISCHARGE_Pin, GPIO_PIN_SET);
  SelectCoil(index, xAxis);
  uint8_t valid = Excite();
  if (valid)
  {
#if FULL_TABLET
    /* Starting values only: adjust blanking and integration on the scope. */
    DelayUs(xAxis ? 10 : 3);
    HAL_GPIO_WritePin(DISCHARGE_GPIO_Port, DISCHARGE_Pin, GPIO_PIN_RESET);
    DelayUs(100);
#endif
    /* Bench mode: use an isolated, known DC voltage on ADC1. */
    valid = ReadADC(sample);
  }
  HAL_GPIO_WritePin(DISCHARGE_GPIO_Port, DISCHARGE_Pin, GPIO_PIN_SET);
  DisableMux();
  return valid;
}

static uint8_t FindPeak(const uint16_t *samples, uint8_t count)
{
  uint8_t peak = 0;
  for (uint8_t i = 1; i < count; i++)
  {
    if (samples[i] > samples[peak])
    {
      peak = i;
    }
  }
  return peak;
}

#if FULL_TABLET
/* CODE 6: three-point quadratic interpolation, in hundredths of a coil. */
static int16_t Interpolate(const uint16_t *samples, uint8_t count, uint8_t peak)
{
  float position = peak;
  if (peak > 0 && peak < count - 1)
  {
    float left = samples[peak - 1];
    float center = samples[peak];
    float right = samples[peak + 1];
    float denominator = left - 2.0f * center + right;
    if (denominator != 0.0f)
    {
      position += 0.5f * (left - right) / denominator;
    }
  }
  return (int16_t)(position * 100.0f + 0.5f);
}
#endif

/* USER CODE END 4 */

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the AcqTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN 5 */
  ScanFrame_t scan;
  uint32_t nextWake = osKernelGetTickCount();
  uint32_t period = osKernelGetTickFreq() / 200U;
  if (period == 0U)
  {
    period = 1U;
  }
  DisableMux();
#if FULL_TABLET
  ExciterMode(GPIO_MODE_INPUT);
#endif

  /* Infinite loop */
  for(;;)
  {
    scan = (ScanFrame_t){0};
    scan.valid = 1;
#if FULL_TABLET
    for (uint8_t i = 0; i < X_COILS && scan.valid; i++)
      scan.valid = TakeSample(i, 1, &scan.x[i]);
    for (uint8_t i = 0; i < Y_COILS && scan.valid; i++)
      scan.valid = TakeSample(i, 0, &scan.y[i]);
#else
    for (uint8_t i = 0; i < 8 && scan.valid; i++)
      scan.valid = TakeSample(i, 1, &scan.x[i]);
#endif

    /* CODE 4: send the scan to the position task. */
    osMessageQueuePut(SampleQueueHandle, &scan, 0, 0);

    nextWake += period;
    if (osDelayUntil(nextWake) != osOK)
    {
      nextWake = osKernelGetTickCount();
      osDelay(1);
    }
  }
  /* USER CODE END 5 */
}

/* USER CODE BEGIN Header_StartTask02 */
/**
* @brief Function implementing the PosTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTask02 */
void StartTask02(void *argument)
{
  /* USER CODE BEGIN StartTask02 */
  ScanFrame_t scan;
  PositionFrame_t position;

  /* Infinite loop */
  for(;;)
  {
    if (osMessageQueueGet(SampleQueueHandle, &scan, NULL, osWaitForever) == osOK)
    {
      position = (PositionFrame_t){0};
      position.valid = scan.valid;
      if (scan.valid)
      {
#if FULL_TABLET
        uint8_t maxX = FindPeak(scan.x, X_COILS);
        uint8_t maxY = FindPeak(scan.y, Y_COILS);
        position.strength = scan.x[maxX];

        /* CODE 5: pen detection. */
        position.pen_present = (scan.x[maxX] > PEN_THRESHOLD &&
                                scan.y[maxY] > PEN_THRESHOLD);
        if (position.pen_present)
        {
          /* CODE 6: X/Y position. */
          position.x = Interpolate(scan.x, X_COILS, maxX);
          position.y = Interpolate(scan.y, Y_COILS, maxY);
        }
#else
        /* Bench mode reports a MUX channel, not a physical X/Y position. */
        uint8_t peak = FindPeak(scan.x, 8);
        position.x = peak;
        position.strength = scan.x[peak];
#endif
      }
      osMessageQueuePut(PositionQueueHandle, &position, 0, 0);
    }
  }
  /* USER CODE END StartTask02 */
}

/* USER CODE BEGIN Header_StartTask03 */
/**
* @brief Function implementing the CommTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTask03 */
void StartTask03(void *argument)
{
  /* USER CODE BEGIN StartTask03 */
  PositionFrame_t position;
  char buffer[50];

  /* Infinite loop */
  for(;;)
  {
    if (osMessageQueueGet(PositionQueueHandle, &position, NULL, osWaitForever) == osOK)
    {
      /* CODE 7: format the report. */
      int length;
      if (!position.valid)
      {
        length = snprintf(buffer, sizeof(buffer), "ERR\r\n");
      }
      else
      {
#if FULL_TABLET
        length = snprintf(buffer, sizeof(buffer), "%d,%d,%u\r\n",
                          (int)position.x, (int)position.y,
                          (unsigned int)position.pen_present);
#else
        length = snprintf(buffer, sizeof(buffer), "CH=%d,ADC=%u\r\n",
                          (int)position.x, (unsigned int)position.strength);
#endif
      }

      /* CODE 8: transmit through USART2. */
      if (length > 0 && length < (int)sizeof(buffer))
      {
        HAL_UART_Transmit(&huart2, (uint8_t *)buffer, (uint16_t)length, 10);
      }
    }
  }
  /* USER CODE END StartTask03 */
}

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM6 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM6)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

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
#ifdef USE_FULL_ASSERT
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

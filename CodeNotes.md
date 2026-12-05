# V2 Code Notes

These are my notes on how the V2 code runs. The code review currently covers initialization, task and queue creation, system clock configuration, and part of ADC initialization. It is not a complete line-by-line review yet.

## 1. Initialization

```c
HAL_Init();
SystemClock_Config();
MX_GPIO_Init();
MX_DMA_Init();
MX_ADC1_Init();
MX_TIM2_Init();
MX_TIM16_Init();
MX_USART2_UART_Init();
```

| Function | Why it is used |
| --- | --- |
| `HAL_Init()` | Initializes the HAL, its timebase and interrupt priority grouping. |
| `SystemClock_Config()` | Sets the MCU and bus clocks. |
| `MX_GPIO_Init()` | Configures physical input and output pins. |
| `MX_DMA_Init()` | Initializes DMA for moving ADC data into memory. |
| `MX_ADC1_Init()` | Configures the ADC. |
| `MX_TIM2_Init()` | Configures the timer used for microsecond delays. |
| `MX_TIM16_Init()` | Configures the excitation PWM timer. |
| `MX_USART2_UART_Init()` | Configures serial communication with the PC. |

### ADC calibration

```c
if (HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED) != HAL_OK)
{
    Error_Handler();
}
```

Calibration reduces internal ADC offset error. Single-ended means the input voltage is measured relative to ground. If calibration fails, the code calls the error handler.

### TIM2

```c
__HAL_TIM_SET_AUTORELOAD(&htim2, 0xFFFFFFFFU);
if (HAL_TIM_Base_Start(&htim2) != HAL_OK)
{
    Error_Handler();
}
```

TIM2 is a 32-bit counter. Setting the auto-reload value to `0xFFFFFFFFU` lets it count across its full range. It is used for delays after switching MUX channels and for the timeout in `Excite()` if TIM16 does not stop as expected after its 50-cycle PWM burst.

With an 80 MHz timer clock and prescaler of 79:

```
Counter frequency = 80 MHz / (79 + 1) = 1 MHz
Counter increment = 1 µs
Wrap time = 2^32 × 1 µs ≈ 71.6 minutes
```

`HAL_TIM_Base_Start()` starts the timer counting. If it fails, the code calls the error handler.

## 2. FreeRTOS initialization

```c
osKernelInitialize();
```

Initializes the RTOS kernel so that tasks and queues can be created.

### Message queues

```c
SampleQueueHandle = osMessageQueueNew(4, sizeof(ScanFrame_t),
                                      &SampleQueue_attributes);
PositionQueueHandle = osMessageQueueNew(4, sizeof(PositionFrame_t),
                                        &PositionQueue_attributes);
if (SampleQueueHandle == NULL || PositionQueueHandle == NULL)
{
    Error_Handler();
}
```

- `SampleQueue`: holds up to four scan frames containing coil readings from the ADC. Transfers data from acquisition to processing.
- `PositionQueue`: holds up to four position frames. Transfers data from processing to communication.
- The handles are checked to make sure both queues were created successfully.

### Task creation

```c
AcqTaskHandle = osThreadNew(StartDefaultTask, NULL, &AcqTask_attributes);
PosTaskHandle = osThreadNew(StartTask02, NULL, &PosTask_attributes);
CommTaskHandle = osThreadNew(StartTask03, NULL, &CommTask_attributes);
if (AcqTaskHandle == NULL || PosTaskHandle == NULL || CommTaskHandle == NULL)
{
    Error_Handler();
}
```

These create the three tasks and check for failures in task creation.

```c
osKernelStart();
while (1)
{
}
```

Starts the scheduler, which takes over task execution. The empty loop is a fallback if the scheduler call returns.

## 3. System clock configuration

`SystemClock_Config()` configures the MCU clock to 80 MHz. The oscillator and clock configuration structures are initialized to zero before setting their fields.

Voltage regulator Scale 1 supports the 80 MHz operation used here. The code enables the MSI oscillator and PLL, then configures the PLL as follows:

| Setting | Value |
| --- | --- |
| MSI range | `RCC_MSIRANGE_6` (4 MHz) |
| PLLM | 1 |
| PLLN | 40 |
| PLLR | 2 |
| PLLP | 7 |
| PLLQ | 2 |
| SYSCLK source | PLL clock |
| AHB, APB1, APB2 dividers | 1 |
| Flash latency | 4 |

```
SYSCLK = (4 MHz / 1) × 40 / 2 = 80 MHz
```

The AHB and APB clocks are configured for 80 MHz. RCC manages clock distribution and resets. The PLL (phase-locked loop) allows the clock frequency to be multiplied. The HAL clock configuration calls are checked for errors.

## 4. ADC1 configuration

`MX_ADC1_Init()` initializes ADC configuration structures and selects ADC1. The channel configuration determines the analog input and sampling time.

### ADC conversion time

```c
hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
hadc1.Init.Resolution = ADC_RESOLUTION_12B;
```

```
ADC clock = 80 MHz / 4 = 20 MHz
ADC clock period = 1 / 20,000,000 = 50 ns
Sampling time = 47.5 cycles
12-bit conversion time = 12.5 cycles
Total = (47.5 + 12.5) × 50 ns = 3 µs
```

This is the nominal ADC sampling and conversion time. It does not include software, DMA notification, MUX settling or other overhead.

| ADC setting | Meaning |
| --- | --- |
| `ADC_RESOLUTION_12B` | 12-bit resolution |
| `ADC_DATAALIGN_RIGHT` | Right-aligns the ADC result |
| `ADC_SCAN_DISABLE` | Does not automatically scan multiple ADC channels |
| `ADC_EOC_SINGLE_CONV` | Signals end of each conversion |
| `LowPowerAutoWait = DISABLE` | Does not wait for the previous result to be read before permitting a new conversion |
| `ContinuousConvMode = DISABLE` | One conversion per software trigger in this configuration |
| `NbrOfConversion = 1` | One conversion in the sequence |
| `DiscontinuousConvMode = DISABLE` | No discontinuous sequence mode |
| `ADC_SOFTWARE_START` | Software determines when ADC conversion begins |
| `ADC_EXTERNALTRIGCONVEDGE_NONE` | No external trigger edge |
| `DMAContinuousRequests = DISABLE` | No continuous DMA requests |
| `ADC_OVR_DATA_PRESERVED` | Preserves unread ADC data if overrun occurs |
| `OversamplingMode = DISABLE` | No hardware oversampling |
| `ADC_MODE_INDEPENDENT` | ADC operates independently |

The ADC initialization result is checked and `Error_Handler()` is called on failure.

## 5. V3 plan — ADC semaphore

V2 uses thread flags to notify AcqTask when ADC/DMA finishes. The task can already block while waiting for that notification.

For V3, I plan to use a binary semaphore as the completion notification instead. A semaphore can be released by the ADC completion callback and acquired by the waiting task. The ADC error and timeout paths still need to be handled.

```
AcqTask starts ADC + DMA
    -> AcqTask waits for semaphore
    -> DMA completes
    -> Interrupt callback releases semaphore
    -> AcqTask wakes and reads result
```

I also plan to verify ADC/DMA operation and the timer-generated PWM waveform with an oscilloscope.

## Source files referenced in my notes

- `Core/Src/main.c`
- `stm32l4xx_hal_adc_ex.c`
- `stm32l4xx_hal_tim.h`
- `stm32l4xx_hal_tim.c`
- `cmsis_os2.c`

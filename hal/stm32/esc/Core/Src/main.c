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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <stdlib.h>

#include "drive.h"
#include "fault.h"
#include "gate_driver.h"
#include "gpio.h"
#include "pwm.h"
#include "stdio_uart.h"
#include "trapezoidal.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* 1 runs the scope tests with the motor disconnected, 0 runs the drive */
#define BENCH_SCOPE_TEST 0

/* The bulk caps charge through the bench supply current limit, ~0.2 s at 0.2 A */
#define VM_SETTLE_MS 1000U

#define CMD_LINE_SIZE 16U
#define SLOW_TICK_MS 500U

/* TODO: remove with the break test. Steps of the 500 ms loop */
#define BREAK_TEST_TRIP 10U
#define BREAK_TEST_CAUSE_GONE 11U
#define BREAK_TEST_CLEAR 13U

/* TODO: remove with the scope test. Kept low, a high duty start trips the break */
#define SCOPE_TEST_DUTY 0.10f
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c3;

TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */
static bool gate_driver_ok = false;
static bool fault_logged = false;
static uint32_t break_test_step = 0U;
static uint8_t hall_test_last = 0xFFU;
static bool hall_fault_logged = false;
static char cmd_line[CMD_LINE_SIZE];
static uint32_t cmd_len = 0U;
static uint32_t slow_tick_ms = 0U;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_I2C3_Init(void);
static void MX_TIM1_Init(void);
static void MX_TIM2_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void fault_poll(void) {
  static const char *const names[] = {"none", "reset", "vds", "thsd", "vcc uvlo", "unknown"};
  bool active = hal_fault_is_active();
  HalFault_t fault;
  uint8_t status = 0U;

  // log once per fault, the break has already turned the outputs off
  if (active && !fault_logged) {
    fault = hal_fault_get();
    gate_driver_read_status(&status);
    printf("fault %s, driver status 0x%02X, outputs %s\r\n", (fault <= HAL_FAULT_UNKNOWN) ? names[fault] : "?", status,
           hal_pwm_outputs_enabled() ? "on" : "off");
  }

  fault_logged = active;
}

// TODO: remove break test, motor disconnected only
static void break_test_run(void) {
  break_test_step++;

  if (break_test_step == BREAK_TEST_TRIP) {
    // active high polarity trips the break through the BKIN pin and filter while nFAULT stays high
    HAL_GPIO_WritePin(MARKER_GPIO_Port, MARKER_Pin, GPIO_PIN_SET);
    SET_BIT(TIM1->BDTR, TIM_BDTR_BKP);
    printf("break test trip\r\n");
  } else if (break_test_step == BREAK_TEST_CAUSE_GONE) {
    // cause gone but not cleared, so the outputs must stay off
    CLEAR_BIT(TIM1->BDTR, TIM_BDTR_BKP);
    HAL_GPIO_WritePin(MARKER_GPIO_Port, MARKER_Pin, GPIO_PIN_RESET);
    hal_pwm_enable_outputs();
    printf("break test enable without clear, outputs %s\r\n", hal_pwm_outputs_enabled() ? "on" : "off");
  } else if (break_test_step == BREAK_TEST_CLEAR) {
    hal_fault_clear();
    hal_pwm_enable_outputs();
    printf("break test clear, outputs %s\r\n", hal_pwm_outputs_enabled() ? "on" : "off");
    break_test_step = 0U;
  }
}

// logs every hall change, for turning the shaft by hand
static void hall_test_run(void) {
  uint8_t hall = hal_gpio_get_hall_state();

  if (hall != hall_test_last) {
    printf("hall %u (%u%u%u) %s\r\n", hall, (hall >> 2) & 1U, (hall >> 1) & 1U, hall & 1U,
           ((hall == 0U) || (hall == 7U)) ? "invalid" : "valid");
    hall_test_last = hall;
  }
}

static void hall_fault_poll(void) {
  DriveStatus_t status;

  drive_get_status(&status);

  // log once per fault, the outputs are already off
  if (status.hall_fault && !hall_fault_logged) {
    printf("hall fault, hall %u, c to clear\r\n", status.hall);
  }

  hall_fault_logged = status.hall_fault;
}

// nano printf has no %f, so duties print in tenths of a percent
static void status_print(void) {
  DriveStatus_t status;
  unsigned long duty;
  unsigned long target;

  drive_get_status(&status);
  duty = (unsigned long)((status.duty * 1000.0f) + 0.5f);
  target = (unsigned long)((status.duty_target * 1000.0f) + 0.5f);

  printf("duty %lu.%lu of %lu.%lu %%, %s %s, map %u, hall %u, outputs %s%s%s\r\n", duty / 10UL, duty % 10UL,
         target / 10UL, target % 10UL, status.running ? "running" : "stopped", status.reverse ? "rev" : "fwd",
         status.mapping, status.hall, hal_pwm_outputs_enabled() ? "on" : "off", status.hall_fault ? ", hall fault" : "",
         hal_fault_is_active() ? ", driver fault" : "");
}

// the winning line replaces hall_to_step in trapezoidal.c
static void mapping_print(uint8_t mapping) {
  printf("map %u: {", mapping);

  for (uint8_t hall = 0U; hall < 8U; hall++) {
    uint8_t step = drive_get_mapped_step(hall);

    if (step < TRAPEZOIDAL_NUM_STEPS) {
      printf("%uU", step);
    } else {
      printf("0xFFU");
    }

    printf("%s", (hall < 7U) ? ", " : "}\r\n");
  }
}

static void cmd_run(const char *line) {
  char *end;
  long value = strtol(&line[1], &end, 10);
  bool number = (end != &line[1]) && (value >= 0L);
  bool ok = true;

  if (!gate_driver_ok) {
    printf("refused, gate driver init failed\r\n");
    return;
  }

  switch (line[0]) {
    case 'd':
      ok = number && drive_set_duty((float)value / 100.0f);
      break;

    case 's':
      drive_stop();
      break;

    case 'f':
    case 'r':
      ok = drive_set_reverse(line[0] == 'r');
      break;

    case 'm':
      ok = number && (value < (long)DRIVE_NUM_MAPPINGS) && drive_set_mapping((uint8_t)value);
      break;

    case 'c':
      ok = drive_clear_fault();
      break;

    case '?':
      break;

    default:
      printf("d <0-85> duty %%, s stop, f fwd, r rev, m <0-11> mapping, c clear faults, ? status\r\n");
      return;
  }

  printf("%s\r\n", ok ? "ok" : "refused");

  if ((line[0] == 'm') && ok) {
    mapping_print((uint8_t)value);
  }

  status_print();
}

static void cmd_poll(void) {
  char c;

  while (stdio_uart_read_char(&c)) {
    if ((c != '\r') && (c != '\n')) {
      // an overlong line is cut short instead of overflowing
      if (cmd_len < (CMD_LINE_SIZE - 1U)) {
        cmd_line[cmd_len++] = c;
      }
    } else if (cmd_len > 0U) {
      cmd_line[cmd_len] = '\0';
      cmd_len = 0U;
      cmd_run(cmd_line);
    }
  }
}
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
  MX_USART1_UART_Init();
  MX_I2C3_Init();
  MX_TIM1_Init();
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */
  stdio_uart_init(&huart1);

  printf("\r\nesc fw boot\r\n");
  printf("sysclk %lu Hz\r\n", (unsigned long)HAL_RCC_GetSysClockFreq());

  gate_driver_ok = gate_driver_init(&hi2c3);
  printf("gate driver %s\r\n", gate_driver_ok ? "ok" : "init failed");
  printf("gate driver lock check %s\r\n", gate_driver_check_lock() ? "pass" : "fail");

  hal_pwm_init();
  hal_fault_init();
  hal_gpio_init();

  HAL_Delay(VM_SETTLE_MS);

  // TODO: remove phase state scope test, motor disconnected only
  if (BENCH_SCOPE_TEST && gate_driver_ok) {
    const PwmPhaseState_t test_states[NUM_MOTOR_PHASES] = {PWM_PHASE_PWM, PWM_PHASE_LOW, PWM_PHASE_HIZ};
    hal_pwm_set_duty(SCOPE_TEST_DUTY);
    hal_pwm_set_phase_states(test_states);
    hal_pwm_enable_outputs();
    printf("pwm test U pwm, V low, W hiz, outputs %s\r\n", hal_pwm_outputs_enabled() ? "on" : "off");
  } else if (gate_driver_ok) {
    drive_init(HAL_GetTick());
    printf("drive ready, ? for commands\r\n");
  }

  slow_tick_ms = HAL_GetTick();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    if (BENCH_SCOPE_TEST) {
      HAL_GPIO_TogglePin(STAT1_GPIO_Port, STAT1_Pin);
      fault_poll();
      hall_test_run();
      if (gate_driver_ok) {
        break_test_run();
      }
      HAL_Delay(500);
      continue;
    }

    // no blocking delays below, the ramp and the serial input run on every pass
    uint32_t now = HAL_GetTick();

    cmd_poll();

    if (gate_driver_ok) {
      drive_update(now);
    }

    // a log line per edge at speed would stall this loop
    if (!drive_is_running()) {
      hall_test_run();
    }

    if ((now - slow_tick_ms) >= SLOW_TICK_MS) {
      slow_tick_ms = now;
      HAL_GPIO_TogglePin(STAT1_GPIO_Port, STAT1_Pin);
      fault_poll();
      hall_fault_poll();
    }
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
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV8;
  RCC_OscInitStruct.PLL.PLLN = 85;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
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
  * @brief I2C3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C3_Init(void)
{

  /* USER CODE BEGIN I2C3_Init 0 */

  /* USER CODE END I2C3_Init 0 */

  /* USER CODE BEGIN I2C3_Init 1 */

  /* USER CODE END I2C3_Init 1 */
  hi2c3.Instance = I2C3;
  hi2c3.Init.Timing = 0x40B285C2;
  hi2c3.Init.OwnAddress1 = 0;
  hi2c3.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c3.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c3.Init.OwnAddress2 = 0;
  hi2c3.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c3.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c3.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c3) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c3, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c3, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C3_Init 2 */

  /* USER CODE END I2C3_Init 2 */

}

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{

  /* USER CODE BEGIN TIM1_Init 0 */

  /* USER CODE END TIM1_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIMEx_BreakInputConfigTypeDef sBreakInputConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};
  TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */

  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 0;
  htim1.Init.CounterMode = TIM_COUNTERMODE_CENTERALIGNED1;
  htim1.Init.Period = 4250;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterOutputTrigger2 = TIM_TRGO2_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sBreakInputConfig.Source = TIM_BREAKINPUTSOURCE_BKIN;
  sBreakInputConfig.Enable = TIM_BREAKINPUTSOURCE_ENABLE;
  sBreakInputConfig.Polarity = TIM_BREAKINPUTSOURCE_POLARITY_HIGH;
  if (HAL_TIMEx_ConfigBreakInput(&htim1, TIM_BREAKINPUT_BRK, &sBreakInputConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  sConfigOC.OCIdleState = TIM_OCIDLESTATE_RESET;
  sConfigOC.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_3) != HAL_OK)
  {
    Error_Handler();
  }
  sBreakDeadTimeConfig.OffStateRunMode = TIM_OSSR_ENABLE;
  sBreakDeadTimeConfig.OffStateIDLEMode = TIM_OSSI_ENABLE;
  sBreakDeadTimeConfig.LockLevel = TIM_LOCKLEVEL_OFF;
  sBreakDeadTimeConfig.DeadTime = 85;
  sBreakDeadTimeConfig.BreakState = TIM_BREAK_ENABLE;
  sBreakDeadTimeConfig.BreakPolarity = TIM_BREAKPOLARITY_LOW;
  sBreakDeadTimeConfig.BreakFilter = 7;
  sBreakDeadTimeConfig.BreakAFMode = TIM_BREAK_AFMODE_INPUT;
  sBreakDeadTimeConfig.Break2State = TIM_BREAK2_DISABLE;
  sBreakDeadTimeConfig.Break2Polarity = TIM_BREAK2POLARITY_HIGH;
  sBreakDeadTimeConfig.Break2Filter = 0;
  sBreakDeadTimeConfig.Break2AFMode = TIM_BREAK_AFMODE_INPUT;
  sBreakDeadTimeConfig.AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE;
  if (HAL_TIMEx_ConfigBreakDeadTime(&htim1, &sBreakDeadTimeConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM1_Init 2 */
  __HAL_DBGMCU_FREEZE_TIM1();
  /* USER CODE END TIM1_Init 2 */
  HAL_TIM_MspPostInit(&htim1);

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
  TIM_HallSensor_InitTypeDef sConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 169;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 4294967295;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV4;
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
  sConfig.IC1Polarity = TIM_ICPOLARITY_RISING;
  sConfig.IC1Prescaler = TIM_ICPSC_DIV1;
  sConfig.IC1Filter = 15;
  sConfig.Commutation_Delay = 0;
  if (HAL_TIMEx_HallSensor_Init(&htim2, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_OC2REF;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart1.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart1, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart1, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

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
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, MARKER_Pin|STAT1_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : MARKER_Pin */
  GPIO_InitStruct.Pin = MARKER_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(MARKER_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : STAT1_Pin */
  GPIO_InitStruct.Pin = STAT1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(STAT1_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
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

/*******************************************************************************************************************************
 * @file   gpio.c
 *
 * @brief  Source file for the STM32 GPIO module
 *
 * @date   2026-12-06
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */
#include <stddef.h>
#include <stdint.h>

/* Inter-component Headers */
#include "main.h"
#include "stm32g4xx_hal.h"

/* Intra-component Headers */
#include "gpio.h"

/*******************************************************************************************************************************
 * Private Variables
 *******************************************************************************************************************************/

extern TIM_HandleTypeDef htim2;

static volatile uint8_t hall_state = 0U;
static HalHallCallback_t hall_callback = NULL;

/*******************************************************************************************************************************
 * Function Definitions
 *******************************************************************************************************************************/

static uint8_t _gpio_read_hall(void) {
  // one port read so all three bits come from the same instant, HA is the top bit but the lowest pin
  uint32_t idr = READ_REG(HA_GPIO_Port->IDR);

  return (uint8_t)((((idr & HA_Pin) != 0U) << 2) | (((idr & HB_Pin) != 0U) << 1) | ((idr & HC_Pin) != 0U));
}

void hal_gpio_init(void) {
  // a motor at rest makes no edges, so read the start position once
  hall_state = _gpio_read_hall();
  HAL_TIMEx_HallSensor_Start_IT(&htim2);
}

uint8_t hal_gpio_get_hall_state(void) {
  return hall_state;
}

// TODO: edge timestamps for the speed readout
uint32_t hal_gpio_get_hall_timestamp_us(void) {
  return 0U;
}

void hal_gpio_set_hall_callback(HalHallCallback_t callback) {
  hall_callback = callback;
}

// TIM2 XORs the three halls and fires once per filtered edge
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim) {
  if (htim->Instance == TIM2) {
    hall_state = _gpio_read_hall();

    if (hall_callback != NULL) {
      hall_callback(hall_state);
    }
  }
}

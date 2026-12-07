/*******************************************************************************************************************************
 * @file   fault.c
 *
 * @brief  Source file for the STM32 fault module
 *
 * @date   2026-12-06
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* Inter-component Headers */
#include "main.h"
#include "stm32g4xx_hal.h"

/* Intra-component Headers */
#include "fault.h"
#include "gate_driver.h"

/*******************************************************************************************************************************
 * Private defines and enums
 *******************************************************************************************************************************/

/* DS13630 Table 25 */
#define FAULT_STATUS_RESET 0x08U
#define FAULT_STATUS_VDS_P 0x04U
#define FAULT_STATUS_THSD 0x02U
#define FAULT_STATUS_VCC_UVLO 0x01U

/* Tick is 1 ms, so this waits at least 1 ms for nFAULT to rise and pass the break filter */
#define FAULT_CLEAR_TIMEOUT_MS 2U

/*******************************************************************************************************************************
 * Function Definitions
 *******************************************************************************************************************************/

static bool _fault_nfault_low(void) {
  return HAL_GPIO_ReadPin(NFAULT_GPIO_Port, NFAULT_Pin) == GPIO_PIN_RESET;
}

static bool _fault_break_latched(void) {
  return READ_BIT(TIM1->SR, TIM_SR_BIF) != 0U;
}

void hal_fault_init(void) {
  // the driver holds nFAULT low from power up until its faults are cleared, so a cold boot trips the break
  printf("fault at init: nfault %s, break %s\r\n", _fault_nfault_low() ? "low" : "high",
         _fault_break_latched() ? "latched" : "clear");

  hal_fault_clear();

  printf("fault after clear: nfault %s, break %s\r\n", _fault_nfault_low() ? "low" : "high",
         _fault_break_latched() ? "latched" : "clear");
}

bool hal_fault_is_active(void) {
  return _fault_break_latched() || _fault_nfault_low();
}

HalFault_t hal_fault_get(void) {
  uint8_t status;

  if (!hal_fault_is_active()) {
    return HAL_FAULT_NONE;
  }

  if (!gate_driver_read_status(&status)) {
    return HAL_FAULT_UNKNOWN;
  }

  if ((status & FAULT_STATUS_VDS_P) != 0U) {
    return HAL_FAULT_VDS_PROTECTION;
  }

  if ((status & FAULT_STATUS_THSD) != 0U) {
    return HAL_FAULT_THERMAL_SHUTDOWN;
  }

  if ((status & FAULT_STATUS_VCC_UVLO) != 0U) {
    return HAL_FAULT_VCC_UVLO;
  }

  if ((status & FAULT_STATUS_RESET) != 0U) {
    return HAL_FAULT_RESET;
  }

  // a VDS fault clears itself once the break holds every input low, so the cause can be gone by now
  return HAL_FAULT_UNKNOWN;
}

void hal_fault_clear(void) {
  uint32_t start;

  // BIF can't be cleared while nFAULT is low, so the driver goes first
  gate_driver_clear_faults();

  start = HAL_GetTick();

  // SR is clear on write 0, so only BIF gets a 0
  do {
    WRITE_REG(TIM1->SR, ~TIM_SR_BIF);
  } while (_fault_break_latched() && ((HAL_GetTick() - start) < FAULT_CLEAR_TIMEOUT_MS));
}

// TODO: hal_fault_is_ready once READY (PE14) is configured

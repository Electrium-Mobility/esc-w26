/*******************************************************************************************************************************
 * @file   gate_driver.c
 *
 * @brief  Source file for the STSPIN32G4 gate driver configuration
 *
 * @date   2026-12-04
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */
#include <stddef.h>
#include <stdio.h>

/* Inter-component Headers */

/* Intra-component Headers */
#include "gate_driver.h"

/*******************************************************************************************************************************
 * Private defines and enums
 *******************************************************************************************************************************/

/* HAL takes the 7 bit address already shifted left */
#define GATE_DRIVER_I2C_ADDR (0x47U << 1)
#define GATE_DRIVER_TIMEOUT_MS 10U

/* DS13630 5.5.5 */
#define GATE_DRIVER_REG_POWMNG 0x01U
#define GATE_DRIVER_REG_LOGIC 0x02U
#define GATE_DRIVER_REG_CLEAR 0x09U
#define GATE_DRIVER_REG_LOCK 0x0BU
#define GATE_DRIVER_REG_STATUS 0x80U

/* Unlocked when LOCK[3:0] is the bitwise not of NLOCK[7:4] */
#define GATE_DRIVER_UNLOCK 0xF0U
#define GATE_DRIVER_LOCK 0x00U

/* POWMNG bits 6:5 turn off the regulators that power the MCU, so only VCC_VAL is touched */
#define GATE_DRIVER_VCC_VAL_MASK 0x03U
#define GATE_DRIVER_VCC_VAL_10V 0x01U
#define GATE_DRIVER_VCC_SETTLE_MS 10U /* soft start is 3.3 ms typ */

/* VDS_P_DEG 6 us, DTMIN on, ILOCK on */
#define GATE_DRIVER_LOGIC_MASK 0x0FU
#define GATE_DRIVER_LOGIC_VALUE 0x03U
#define GATE_DRIVER_VDS_P_DEG_MASK 0x0CU

#define GATE_DRIVER_CLEAR_ALL 0xFFU

/* Bits 6:4 are unused. Clean means locked with no faults */
#define GATE_DRIVER_STATUS_MASK 0x8FU
#define GATE_DRIVER_STATUS_LOCKED 0x80U
#define GATE_DRIVER_STATUS_UVLO 0x01U
#define GATE_DRIVER_STATUS_CLEAN 0x80U

/* On a current limited supply the bulk caps take ~170 ms to charge, so the MCU can boot before VCC is up */
#define GATE_DRIVER_UVLO_TIMEOUT_MS 500U

/*******************************************************************************************************************************
 * Private Variables
 *******************************************************************************************************************************/

static I2C_HandleTypeDef *gate_driver_i2c = NULL;

/*******************************************************************************************************************************
 * Function Definitions
 *******************************************************************************************************************************/

static bool _gate_driver_read_reg(uint8_t reg, uint8_t *value) {
  if (gate_driver_i2c == NULL) {
    return false;
  }

  return HAL_I2C_Mem_Read(gate_driver_i2c, GATE_DRIVER_I2C_ADDR, reg, I2C_MEMADD_SIZE_8BIT, value, 1U,
                          GATE_DRIVER_TIMEOUT_MS) == HAL_OK;
}

static bool _gate_driver_write_reg(uint8_t reg, uint8_t value) {
  if (gate_driver_i2c == NULL) {
    return false;
  }

  return HAL_I2C_Mem_Write(gate_driver_i2c, GATE_DRIVER_I2C_ADDR, reg, I2C_MEMADD_SIZE_8BIT, &value, 1U,
                           GATE_DRIVER_TIMEOUT_MS) == HAL_OK;
}

/* Read back because a locked register can drop a write without an I2C error */
static bool _gate_driver_update_reg(uint8_t reg, uint8_t mask, uint8_t value) {
  uint8_t old_value;
  uint8_t new_value;
  uint8_t check;

  if (!_gate_driver_read_reg(reg, &old_value)) {
    return false;
  }

  new_value = (uint8_t)((old_value & ~mask) | (value & mask));

  if (!_gate_driver_write_reg(reg, new_value)) {
    return false;
  }

  if (!_gate_driver_read_reg(reg, &check)) {
    return false;
  }

  return check == new_value;
}

/* VCC UVLO isn't latched, it clears once VCC rises above 5.5 V */
static bool _gate_driver_wait_vcc(void) {
  uint32_t start = HAL_GetTick();
  uint8_t status;

  do {
    if (!gate_driver_read_status(&status)) {
      return false;
    }

    if ((status & GATE_DRIVER_STATUS_UVLO) == 0U) {
      return true;
    }

    HAL_Delay(1U);
  } while ((HAL_GetTick() - start) < GATE_DRIVER_UVLO_TIMEOUT_MS);

  return false;
}

static bool _gate_driver_fail(const char *step) {
  printf("gate driver %s failed\r\n", step);
  return false;
}

bool gate_driver_init(I2C_HandleTypeDef *hi2c) {
  uint8_t status;

  gate_driver_i2c = hi2c;

  if (!gate_driver_read_status(&status)) {
    return _gate_driver_fail("status read");
  }
  printf("gate driver status at boot 0x%02X\r\n", status);

  if (!_gate_driver_wait_vcc()) {
    return _gate_driver_fail("vcc uvlo wait");
  }

  /* Unlocked forces all gate outputs low, so any failure past here leaves the bridge off */
  if (!_gate_driver_write_reg(GATE_DRIVER_REG_LOCK, GATE_DRIVER_UNLOCK)) {
    return _gate_driver_fail("unlock");
  }

  if (!_gate_driver_update_reg(GATE_DRIVER_REG_POWMNG, GATE_DRIVER_VCC_VAL_MASK, GATE_DRIVER_VCC_VAL_10V)) {
    return _gate_driver_fail("vcc");
  }
  HAL_Delay(GATE_DRIVER_VCC_SETTLE_MS);

  if (!_gate_driver_update_reg(GATE_DRIVER_REG_LOGIC, GATE_DRIVER_LOGIC_MASK, GATE_DRIVER_LOGIC_VALUE)) {
    return _gate_driver_fail("logic");
  }

  if (!_gate_driver_write_reg(GATE_DRIVER_REG_CLEAR, GATE_DRIVER_CLEAR_ALL)) {
    return _gate_driver_fail("clear");
  }

  if (!_gate_driver_write_reg(GATE_DRIVER_REG_LOCK, GATE_DRIVER_LOCK)) {
    return _gate_driver_fail("lock");
  }

  if (!gate_driver_read_status(&status)) {
    return _gate_driver_fail("status read");
  }
  printf("gate driver status after init 0x%02X\r\n", status);

  if ((status & GATE_DRIVER_STATUS_MASK) != GATE_DRIVER_STATUS_CLEAN) {
    return _gate_driver_fail("status check");
  }

  return true;
}

bool gate_driver_read_status(uint8_t *status) {
  return _gate_driver_read_reg(GATE_DRIVER_REG_STATUS, status);
}

/* CLEAR isn't a protected register, so this works while locked */
bool gate_driver_clear_faults(void) {
  return _gate_driver_write_reg(GATE_DRIVER_REG_CLEAR, GATE_DRIVER_CLEAR_ALL);
}

bool gate_driver_check_lock(void) {
  uint8_t status;
  uint8_t before;
  uint8_t after;
  bool acked;

  if (!gate_driver_read_status(&status) || ((status & GATE_DRIVER_STATUS_LOCKED) == 0U)) {
    return false;
  }

  if (!_gate_driver_read_reg(GATE_DRIVER_REG_LOGIC, &before)) {
    return false;
  }

  /* Only the deglitch bits change, so a write that does land is harmless */
  acked = _gate_driver_write_reg(GATE_DRIVER_REG_LOGIC, (uint8_t)(before ^ GATE_DRIVER_VDS_P_DEG_MASK));
  printf("gate driver locked write %s\r\n", acked ? "acked" : "nacked");

  if (!_gate_driver_read_reg(GATE_DRIVER_REG_LOGIC, &after)) {
    return false;
  }

  if (after != before) {
    _gate_driver_write_reg(GATE_DRIVER_REG_LOGIC, before);
    return false;
  }

  return true;
}

#pragma once

/*******************************************************************************************************************************
 * @file   gate_driver.h
 *
 * @brief  Header file for the STSPIN32G4 gate driver configuration
 *
 * @date   2026-12-04
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */
#include <stdbool.h>
#include <stdint.h>

/* Inter-component Headers */
#include "stm32g4xx_hal.h"

/* Intra-component Headers */

/**
 * @defgroup GateDriver Gate driver module
 * @brief    Configures the gate driver over its internal I2C bus
 * @{
 */

/*******************************************************************************************************************************
 * Function declarations
 *******************************************************************************************************************************/

/**
 * @brief   Configures the gate driver and leaves it locked
 * @param   hi2c Initialized handle for the gate driver's I2C bus
 * @return  True if every step succeeded and the status is clean
 */
bool gate_driver_init(I2C_HandleTypeDef *hi2c);

/**
 * @brief   Reads the gate driver status register
 * @param   status Output for the raw status byte
 * @return  True if the read succeeded
 */
bool gate_driver_read_status(uint8_t *status);

/**
 * @brief   Clears the gate driver's latched faults
 * @return  True if the write was acknowledged
 */
bool gate_driver_clear_faults(void);

/**
 * @brief   Tries a protected write while locked and checks the register kept its value
 * @return  True if the driver is locked and the write was ignored
 */
bool gate_driver_check_lock(void);

/** @} */

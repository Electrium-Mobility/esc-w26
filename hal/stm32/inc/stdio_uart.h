#pragma once

/*******************************************************************************************************************************
 * @file   stdio_uart.h
 *
 * @brief  Header file for routing printf to a UART
 *
 * @date   2026-12-04
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "stm32g4xx_hal.h"

/* Intra-component Headers */

/**
 * @defgroup StdioUart Stdio UART module
 * @brief    Sends stdout and stderr out a UART so printf works on target
 * @{
 */

/*******************************************************************************************************************************
 * Function declarations
 *******************************************************************************************************************************/

/**
 * @brief   Selects the UART that printf writes to
 * @param   huart Initialized UART handle
 */
void stdio_uart_init(UART_HandleTypeDef *huart);

/** @} */

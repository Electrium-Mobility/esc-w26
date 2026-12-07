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
#include <stdbool.h>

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
 * @brief   Selects the UART that printf writes to and starts receiving on it
 * @param   huart Initialized UART handle
 */
void stdio_uart_init(UART_HandleTypeDef *huart);

/**
 * @brief   Takes the next received character, if one is waiting
 * @param   c Received character
 * @return  True if a character was read, false otherwise
 */
bool stdio_uart_read_char(char *c);

/** @} */

/*******************************************************************************************************************************
 * @file   stdio_uart.c
 *
 * @brief  Source file for routing printf to a UART
 *
 * @date   2026-12-04
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */
#include <stddef.h>
#include <unistd.h>

/* Inter-component Headers */

/* Intra-component Headers */
#include "stdio_uart.h"

/*******************************************************************************************************************************
 * Private defines and enums
 *******************************************************************************************************************************/

/* Long enough for a 1024 byte stdout flush at 115200 baud (~89 ms) */
#define STDIO_UART_TX_TIMEOUT_MS 200U

/*******************************************************************************************************************************
 * Private Variables
 *******************************************************************************************************************************/

static UART_HandleTypeDef *stdio_uart_handle = NULL;

/*******************************************************************************************************************************
 * Function Definitions
 *******************************************************************************************************************************/

void stdio_uart_init(UART_HandleTypeDef *huart) {
  stdio_uart_handle = huart;
}

/* Overrides the weak _write in syscalls.c. newlib calls it whenever stdout or stderr flushes */
int _write(int file, char *ptr, int len) {
  if ((file != STDOUT_FILENO) && (file != STDERR_FILENO)) {
    return -1;
  }

  /* Drop output until a UART is set so an early printf can't touch an uninitialized handle */
  if (stdio_uart_handle == NULL) {
    return len;
  }

  if (HAL_UART_Transmit(stdio_uart_handle, (uint8_t *)ptr, (uint16_t)len, STDIO_UART_TX_TIMEOUT_MS) != HAL_OK) {
    return -1;
  }

  return len;
}

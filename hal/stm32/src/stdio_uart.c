/*******************************************************************************************************************************
 * @file   stdio_uart.c
 *
 * @brief  Source file for routing printf to a UART
 *
 * @date   2026-12-04
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>

/* Inter-component Headers */

/* Intra-component Headers */
#include "stdio_uart.h"

/*******************************************************************************************************************************
 * Private defines and enums
 *******************************************************************************************************************************/

/* Long enough for a 1024 byte stdout flush at 115200 baud (~89 ms) */
#define STDIO_UART_TX_TIMEOUT_MS 200U

/* Power of two so the indices wrap with a mask */
#define STDIO_UART_RX_SIZE 64U

/*******************************************************************************************************************************
 * Private Variables
 *******************************************************************************************************************************/

static UART_HandleTypeDef *stdio_uart_handle = NULL;
static uint8_t rx_byte;
static volatile uint8_t rx_buf[STDIO_UART_RX_SIZE];
static volatile uint32_t rx_head = 0U;
static volatile uint32_t rx_tail = 0U;

/*******************************************************************************************************************************
 * Function Definitions
 *******************************************************************************************************************************/

void stdio_uart_init(UART_HandleTypeDef *huart) {
  stdio_uart_handle = huart;
  HAL_UART_Receive_IT(stdio_uart_handle, &rx_byte, 1U);
}

bool stdio_uart_read_char(char *c) {
  if (rx_tail == rx_head) {
    return false;
  }

  *c = (char)rx_buf[rx_tail];
  rx_tail = (rx_tail + 1U) & (STDIO_UART_RX_SIZE - 1U);
  return true;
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

/* One byte per interrupt, so commands typed while printf blocks aren't lost */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
  uint32_t next = (rx_head + 1U) & (STDIO_UART_RX_SIZE - 1U);

  if (huart != stdio_uart_handle) {
    return;
  }

  /* Drop the byte when full instead of overwriting unread ones */
  if (next != rx_tail) {
    rx_buf[rx_head] = rx_byte;
    rx_head = next;
  }

  HAL_UART_Receive_IT(huart, &rx_byte, 1U);
}

/* An overrun ends the reception, so restart it */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
  if (huart == stdio_uart_handle) {
    HAL_UART_Receive_IT(huart, &rx_byte, 1U);
  }
}

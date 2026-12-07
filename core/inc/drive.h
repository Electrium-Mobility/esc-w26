#pragma once

/*******************************************************************************************************************************
 * @file   drive.h
 *
 * @brief  Header file for the open-loop 6-step drive
 *
 * @date   2026-12-06
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */
#include <stdbool.h>
#include <stdint.h>

/* Inter-component Headers */

/* Intra-component Headers */

/**
 * @defgroup Drive Drive module
 * @brief    Hall-triggered 6-step drive with a duty ramp
 * @{
 */

/*******************************************************************************************************************************
 * Private defines and enums
 *******************************************************************************************************************************/

#define DRIVE_NUM_MAPPINGS 12U

/**
 * @brief   Drive state for logging
 */
typedef struct {
  float duty_target; /**< Commanded duty */
  float duty; /**< Duty after the ramp */
  bool running; /**< Phases follow the halls */
  bool reverse; /**< Drive in reverse */
  bool hall_fault; /**< Invalid hall latched */
  uint8_t mapping; /**< Trial mapping candidate */
  uint8_t hall; /**< Current hall state */
} DriveStatus_t;

/*******************************************************************************************************************************
 * Variables
 *******************************************************************************************************************************/

/*******************************************************************************************************************************
 * Function declarations
 *******************************************************************************************************************************/

/**
 * @brief   Initializes the drive stopped and hooks it to the hall interrupt
 * @param   now_ms Current time in milliseconds
 */
void drive_init(uint32_t now_ms);

/**
 * @brief   Ramps the duty and starts or stops the drive, called on every main loop pass
 * @param   now_ms Current time in milliseconds
 */
void drive_update(uint32_t now_ms);

/**
 * @brief   Sets the duty to ramp to, clamped to the board maximum
 * @param   duty_cmd Duty cycle from 0.0 to 1.0
 * @return  True if accepted, false while faulted or the hall state is invalid
 */
bool drive_set_duty(float duty_cmd);

/**
 * @brief   Floats every phase now and zeroes the duty, so the motor coasts
 */
void drive_stop(void);

/**
 * @brief   Sets the direction
 * @param   reverse_cmd True to drive in reverse
 * @return  True if accepted, false unless stopped
 */
bool drive_set_reverse(bool reverse_cmd);

/**
 * @brief   Selects a trial hall to step mapping
 * @param   mapping_cmd Candidate 0-11, the offset is mapping_cmd % 6 and 6-11 also mirror the order
 * @return  True if accepted, false unless stopped and in range
 */
bool drive_set_mapping(uint8_t mapping_cmd);

/**
 * @brief   Gets the forward step a Hall state maps to with the current candidate
 * @param   hall 3-bit Hall state
 * @return  Step 0-5, or TRAPEZOIDAL_STEP_INVALID on an invalid state
 */
uint8_t drive_get_mapped_step(uint8_t hall);

/**
 * @brief   Clears a latched hall fault and the gate driver faults
 * @return  True if no fault remains, false unless stopped
 */
bool drive_clear_fault(void);

/**
 * @brief   Checks whether the phases are following the halls
 * @return  True if running, false otherwise
 */
bool drive_is_running(void);

/**
 * @brief   Gets the drive state
 * @param   status Filled with the current state
 */
void drive_get_status(DriveStatus_t *status);

/** @} */

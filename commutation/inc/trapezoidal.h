#pragma once

/*******************************************************************************************************************************
 * @file   trapezoidal.h
 *
 * @brief  Header file for the trapezoidal commutation module
 *
 * @date   2026-06-13
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */
#include <stdbool.h>
#include <stdint.h>

/* Inter-component Headers */
#include "pwm.h"

/* Intra-component Headers */
#include "motor.h"

/**
 * @defgroup TrapezoidalCommutation Trapezoidal commutation module
 * @brief    6-step commutation method module for ESC trapezoidal mode
 * @{
 */

/*******************************************************************************************************************************
 * Private defines and enums
 *******************************************************************************************************************************/

#define TRAPEZOIDAL_NUM_STEPS 6U
#define TRAPEZOIDAL_STEP_INVALID 0xFFU

/*******************************************************************************************************************************
 * Function declarations
 *******************************************************************************************************************************/

/**
 * @brief   Initialize trapezoidal commutation method with a configuration
 * @param   cfg Motor configuration to apply
 * @return  true if initialization successful, false otherwise
 */
bool trapezoidal_init(const MotorConfig_t *cfg);

/**
 * @brief   Convert a Hall state to a forward commutation step
 * @param   hall 3-bit Hall state
 * @return  Commutation step index (0-5), or TRAPEZOIDAL_STEP_INVALID on invalid input
 */
uint8_t trapezoidal_hall_to_step(uint8_t hall);

/**
 * @brief   Get the state of each phase for a Hall state and direction
 * @param   hall 3-bit Hall state
 * @param   reverse true to drive in reverse
 * @param   states Output state for each motor phase, all floating on invalid input
 * @return  true if the Hall state is valid, false otherwise
 */
bool trapezoidal_get_phase_states(uint8_t hall, bool reverse, PwmPhaseState_t states[NUM_MOTOR_PHASES]);

/**
 * @brief   Get the state of each phase for a forward step and direction
 * @param   step Forward commutation step (0-5)
 * @param   reverse true to drive in reverse
 * @param   states Output state for each motor phase, all floating on invalid input
 * @return  true if the step is valid, false otherwise
 */
bool trapezoidal_get_step_states(uint8_t step, bool reverse, PwmPhaseState_t states[NUM_MOTOR_PHASES]);

/** @} */

/** @} */

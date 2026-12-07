#pragma once

/*******************************************************************************************************************************
 * @file   pwm.h
 *
 * @brief  Header file for the HAL PWM module
 *
 * @date   2026-03-18
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */
#include <stdbool.h>

/* Inter-component Headers */
#include "esc.h"

/* Intra-component Headers */

/**
 * @defgroup HalPwm HAL PWM module
 * @brief    Hardware abstraction layer interface for inverter output control
 * @{
 */

/**
 * @brief   Per-phase output states
 */
typedef enum {
    PWM_PHASE_HIZ, /**< Both FETs off */
    PWM_PHASE_LOW, /**< Low side on */
    PWM_PHASE_PWM, /**< Complementary PWM */
    NUM_PWM_PHASE_STATES
} PwmPhaseState_t;

/*******************************************************************************************************************************
 * Private defines and enums
 *******************************************************************************************************************************/

/*******************************************************************************************************************************
 * Variables
 *******************************************************************************************************************************/

/*******************************************************************************************************************************
 * Function declarations
 *******************************************************************************************************************************/

/**
 * @brief   Initializes the PWM abstraction layer
 */
void hal_pwm_init(void);

/**
 * @brief   Applies an ESC inverter command to the platform PWM outputs
 * @param   cmd Inverter command to apply
 */
void hal_pwm_apply_inverter_cmd(const EscInverterCmd_t *cmd);

/**
 * @brief   Disables all inverter PWM outputs
 */
void hal_pwm_disable_outputs(void);

/**
 * @brief   Returns whether inverter PWM outputs are currently enabled
 * @return  True if outputs are enabled, false otherwise
 */
bool hal_pwm_outputs_enabled(void);

/**
 * @brief   Enables the inverter PWM outputs
 */
void hal_pwm_enable_outputs(void);

/**
 * @brief   Sets the state of each phase, all applied on the same timer clock
 * @param   states State for each motor phase
 */
void hal_pwm_set_phase_states(const PwmPhaseState_t states[NUM_MOTOR_PHASES]);

/**
 * @brief   Sets the PWM duty cycle, clamped to the board maximum
 * @param   duty Duty cycle from 0.0 to 1.0
 */
void hal_pwm_set_duty(float duty);

/** @} */
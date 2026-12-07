/*******************************************************************************************************************************
 * @file   pwm.c
 *
 * @brief  Source file for the STM32 PWM module
 *
 * @date   2026-12-06
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */
#include <stdbool.h>
#include <stdint.h>

/* Inter-component Headers */
#include "board_config.h"
#include "stm32g4xx_hal.h"

/* Intra-component Headers */
#include "fault.h"
#include "pwm.h"

/*******************************************************************************************************************************
 * Private defines and enums
 *******************************************************************************************************************************/

/* CCxE, CCxNE and the OCxM fields sit 4 bits apart per channel in CCER, 8 bits apart in CCMR */
#define PWM_CCER_SHIFT 4U
#define PWM_CCMR_SHIFT 8U

/*******************************************************************************************************************************
 * Function Definitions
 *******************************************************************************************************************************/

static void _pwm_write_phase(MotorPhase_t phase, PwmPhaseState_t state) {
  // HIZ is forced inactive with only CCxE set: OSSR = 1 drives the low side off too
  uint32_t ocm = (state == PWM_PHASE_PWM) ? TIM_OCMODE_PWM1 : TIM_OCMODE_FORCED_INACTIVE;
  uint32_t ccer_shift = PWM_CCER_SHIFT * (uint32_t)phase;
  uint32_t ccer = TIM_CCER_CC1E;

  if (state != PWM_PHASE_HIZ) {
    ccer |= TIM_CCER_CC1NE;
  }

  switch (phase) {
    case MOTOR_PHASE_A:
      MODIFY_REG(TIM1->CCMR1, TIM_CCMR1_OC1M, ocm);
      break;

    case MOTOR_PHASE_B:
      MODIFY_REG(TIM1->CCMR1, TIM_CCMR1_OC2M, ocm << PWM_CCMR_SHIFT);
      break;

    case MOTOR_PHASE_C:
      MODIFY_REG(TIM1->CCMR2, TIM_CCMR2_OC3M, ocm);
      break;

    default:
      return;
  }

  MODIFY_REG(TIM1->CCER, (TIM_CCER_CC1E | TIM_CCER_CC1NE) << ccer_shift, ccer << ccer_shift);
}

void hal_pwm_init(void) {
  const PwmPhaseState_t off[NUM_MOTOR_PHASES] = {PWM_PHASE_HIZ, PWM_PHASE_HIZ, PWM_PHASE_HIZ};

  CLEAR_BIT(TIM1->BDTR, TIM_BDTR_MOE);

  // state bits wait for a COM event, so all three phases change on the same clock
  SET_BIT(TIM1->CR2, TIM_CR2_CCPC);
  hal_pwm_set_phase_states(off);
  hal_pwm_set_duty(0.0f);

  SET_BIT(TIM1->EGR, TIM_EGR_UG);
  SET_BIT(TIM1->CR1, TIM_CR1_CEN);
}

// TODO: hal_pwm_apply_inverter_cmd, the drive sets phase states and duty directly for now

void hal_pwm_disable_outputs(void) {
  // OSSI = 1 with idle states low, so every gate is driven low
  CLEAR_BIT(TIM1->BDTR, TIM_BDTR_MOE);
}

bool hal_pwm_outputs_enabled(void) {
  return READ_BIT(TIM1->BDTR, TIM_BDTR_MOE) != 0U;
}

void hal_pwm_enable_outputs(void) {
  // a tripped break stays off until hal_fault_clear
  if (hal_fault_is_active()) {
    return;
  }

  SET_BIT(TIM1->BDTR, TIM_BDTR_MOE);
}

void hal_pwm_set_phase_states(const PwmPhaseState_t states[NUM_MOTOR_PHASES]) {
  for (uint32_t i = 0U; i < (uint32_t)NUM_MOTOR_PHASES; i++) {
    PwmPhaseState_t state = (states[i] < NUM_PWM_PHASE_STATES) ? states[i] : PWM_PHASE_HIZ;
    _pwm_write_phase((MotorPhase_t)i, state);
  }

  SET_BIT(TIM1->EGR, TIM_EGR_COMG);
}

void hal_pwm_set_duty(float duty) {
  // also catches NaN
  if (!(duty > 0.0f)) {
    duty = 0.0f;
  } else if (duty > BOARD_PWM_MAX_DUTY) {
    duty = BOARD_PWM_MAX_DUTY;
  }

  uint32_t ccr = (uint32_t)(duty * (float)TIM1->ARR);
  TIM1->CCR1 = ccr;
  TIM1->CCR2 = ccr;
  TIM1->CCR3 = ccr;
}

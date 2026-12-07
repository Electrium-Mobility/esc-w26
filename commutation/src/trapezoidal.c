/*******************************************************************************************************************************
 * @file   trapezoidal.c
 *
 * @brief  Source file for the trapezoidal commutation module
 *
 * @date   2026-06-13
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */
#include <stddef.h>

/* Inter-component Headers */

/* Intra-component Headers */
#include "trapezoidal.h"

/*******************************************************************************************************************************
 * Private Variables
 *******************************************************************************************************************************/
// forward order is 101, 001, 011, 010, 110, 100 (see the trapezoidal_commutation diagram)
static const uint8_t hall_to_step[8] = {
    0xFFU, /* 000 */
    1U,    /* 001 */
    3U,    /* 010 */
    2U,    /* 011 */
    5U,    /* 100 */
    0U,    /* 101 */
    4U,    /* 110 */
    0xFFU  /* 111 */
};

static const PwmPhaseState_t step_to_states[TRAPEZOIDAL_NUM_STEPS][NUM_MOTOR_PHASES] = {
    {PWM_PHASE_PWM, PWM_PHASE_LOW, PWM_PHASE_HIZ}, /* U to V */
    {PWM_PHASE_HIZ, PWM_PHASE_LOW, PWM_PHASE_PWM}, /* W to V */
    {PWM_PHASE_LOW, PWM_PHASE_HIZ, PWM_PHASE_PWM}, /* W to U */
    {PWM_PHASE_LOW, PWM_PHASE_PWM, PWM_PHASE_HIZ}, /* V to U */
    {PWM_PHASE_HIZ, PWM_PHASE_PWM, PWM_PHASE_LOW}, /* V to W */
    {PWM_PHASE_PWM, PWM_PHASE_HIZ, PWM_PHASE_LOW}  /* U to W */
};

/*******************************************************************************************************************************
 * Function Definitions
 *******************************************************************************************************************************/

bool trapezoidal_init(const MotorConfig_t *cfg)
{
    (void)cfg;
    return cfg != NULL;
}

uint8_t trapezoidal_hall_to_step(uint8_t hall)
{
    return hall < 8U ? hall_to_step[hall] : 0xFFU;
}

bool trapezoidal_get_phase_states(uint8_t hall, bool reverse, PwmPhaseState_t states[NUM_MOTOR_PHASES])
{
    return trapezoidal_get_step_states(trapezoidal_hall_to_step(hall), reverse, states);
}

bool trapezoidal_get_step_states(uint8_t step, bool reverse, PwmPhaseState_t states[NUM_MOTOR_PHASES])
{
    if (states == NULL) {
        return false;
    }

    if (step >= TRAPEZOIDAL_NUM_STEPS) {
        // a bad reading must never pick a pair to drive
        for (uint32_t i = 0U; i < (uint32_t)NUM_MOTOR_PHASES; i++) {
            states[i] = PWM_PHASE_HIZ;
        }
        return false;
    }

    // half a revolution on is the same pair with the polarity swapped, so the torque flips
    if (reverse) {
        step = (uint8_t)((step + TRAPEZOIDAL_NUM_STEPS / 2U) % TRAPEZOIDAL_NUM_STEPS);
    }

    for (uint32_t i = 0U; i < (uint32_t)NUM_MOTOR_PHASES; i++) {
        states[i] = step_to_states[step][i];
    }

    return true;
}

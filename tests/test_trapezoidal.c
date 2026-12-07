/*******************************************************************************************************************************
 * @file   test_trapezoidal.c
 *
 * @brief  Host unit tests for the trapezoidal commutation module
 *
 * @date   2026-12-06
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* Inter-component Headers */
#include "trapezoidal.h"

/* Intra-component Headers */

/*******************************************************************************************************************************
 * Private defines and enums
 *******************************************************************************************************************************/

/**
 * @brief   One row of the 6-step diagram
 */
typedef struct {
  uint8_t hall;                             /**< 3-bit Hall state */
  PwmPhaseState_t states[NUM_MOTOR_PHASES]; /**< U, V, W */
} TestStep_t;

/*******************************************************************************************************************************
 * Private Variables
 *******************************************************************************************************************************/

// written from the diagram on its own, not copied from trapezoidal.c
static const TestStep_t forward_steps[TRAPEZOIDAL_NUM_STEPS] = {
  {5U, {PWM_PHASE_PWM, PWM_PHASE_LOW, PWM_PHASE_HIZ}}, /* 101, U to V */
  {4U, {PWM_PHASE_PWM, PWM_PHASE_HIZ, PWM_PHASE_LOW}}, /* 100, U to W */
  {6U, {PWM_PHASE_HIZ, PWM_PHASE_PWM, PWM_PHASE_LOW}}, /* 110, V to W */
  {2U, {PWM_PHASE_LOW, PWM_PHASE_PWM, PWM_PHASE_HIZ}}, /* 010, V to U */
  {3U, {PWM_PHASE_LOW, PWM_PHASE_HIZ, PWM_PHASE_PWM}}, /* 011, W to U */
  {1U, {PWM_PHASE_HIZ, PWM_PHASE_LOW, PWM_PHASE_PWM}}  /* 001, W to V */
};

static const uint8_t invalid_halls[] = {0U, 7U, 8U, 0xFFU};

static uint32_t checks_run = 0U;
static uint32_t checks_failed = 0U;

/*******************************************************************************************************************************
 * Function Definitions
 *******************************************************************************************************************************/

static const char *_state_name(PwmPhaseState_t state) {
  switch (state) {
    case PWM_PHASE_HIZ:
      return "HIZ";

    case PWM_PHASE_LOW:
      return "LOW";

    case PWM_PHASE_PWM:
      return "PWM";

    default:
      return "???";
  }
}

static void _print_hall(uint8_t hall) {
  printf("%u%u%u", (unsigned)((hall >> 2) & 1U), (unsigned)((hall >> 1) & 1U), (unsigned)(hall & 1U));
}

static void _check(bool ok, const char *what, uint8_t hall) {
  checks_run++;

  if (!ok) {
    checks_failed++;
    printf("  FAIL %s, hall ", what);
    _print_hall(hall);
    printf("\n");
  }
}

static bool _states_equal(const PwmPhaseState_t a[NUM_MOTOR_PHASES], const PwmPhaseState_t b[NUM_MOTOR_PHASES]) {
  for (uint32_t i = 0U; i < (uint32_t)NUM_MOTOR_PHASES; i++) {
    if (a[i] != b[i]) {
      return false;
    }
  }

  return true;
}

// reverse expectation comes from swapping polarity, not from the +3 step shift the module uses
static PwmPhaseState_t _swap_polarity(PwmPhaseState_t state) {
  if (state == PWM_PHASE_PWM) {
    return PWM_PHASE_LOW;
  }
  if (state == PWM_PHASE_LOW) {
    return PWM_PHASE_PWM;
  }

  return state;
}

static void _fill(PwmPhaseState_t states[NUM_MOTOR_PHASES], PwmPhaseState_t state) {
  for (uint32_t i = 0U; i < (uint32_t)NUM_MOTOR_PHASES; i++) {
    states[i] = state;
  }
}

static void _print_table(void) {
  PwmPhaseState_t fwd[NUM_MOTOR_PHASES];
  PwmPhaseState_t rev[NUM_MOTOR_PHASES];

  printf("hall  step  forward U V W  reverse U V W\n");

  for (uint32_t s = 0U; s < TRAPEZOIDAL_NUM_STEPS; s++) {
    uint8_t hall = forward_steps[s].hall;

    trapezoidal_get_phase_states(hall, false, fwd);
    trapezoidal_get_phase_states(hall, true, rev);

    _print_hall(hall);
    printf("   %u     %s %s %s    %s %s %s\n", (unsigned)trapezoidal_hall_to_step(hall),
           _state_name(fwd[0]), _state_name(fwd[1]), _state_name(fwd[2]),
           _state_name(rev[0]), _state_name(rev[1]), _state_name(rev[2]));
  }

  printf("\n");
}

static void _test_forward(void) {
  PwmPhaseState_t states[NUM_MOTOR_PHASES];

  for (uint32_t s = 0U; s < TRAPEZOIDAL_NUM_STEPS; s++) {
    const TestStep_t *row = &forward_steps[s];

    _fill(states, PWM_PHASE_PWM);
    _check(trapezoidal_get_phase_states(row->hall, false, states), "forward returns true", row->hall);
    _check(_states_equal(states, row->states), "forward states match diagram", row->hall);
    _check(trapezoidal_hall_to_step(row->hall) == s, "forward step index", row->hall);
  }
}

static void _test_reverse(void) {
  PwmPhaseState_t states[NUM_MOTOR_PHASES];
  PwmPhaseState_t expected[NUM_MOTOR_PHASES];

  for (uint32_t s = 0U; s < TRAPEZOIDAL_NUM_STEPS; s++) {
    const TestStep_t *row = &forward_steps[s];

    for (uint32_t i = 0U; i < (uint32_t)NUM_MOTOR_PHASES; i++) {
      expected[i] = _swap_polarity(row->states[i]);
    }

    _fill(states, PWM_PHASE_PWM);
    _check(trapezoidal_get_phase_states(row->hall, true, states), "reverse returns true", row->hall);
    _check(_states_equal(states, expected), "reverse is forward with polarity swapped", row->hall);
  }
}

static void _test_invalid(void) {
  PwmPhaseState_t states[NUM_MOTOR_PHASES];
  const PwmPhaseState_t all_hiz[NUM_MOTOR_PHASES] = {PWM_PHASE_HIZ, PWM_PHASE_HIZ, PWM_PHASE_HIZ};

  for (uint32_t h = 0U; h < sizeof(invalid_halls); h++) {
    uint8_t hall = invalid_halls[h];

    _check(trapezoidal_hall_to_step(hall) == TRAPEZOIDAL_STEP_INVALID, "invalid step index", hall);

    for (uint32_t dir = 0U; dir < 2U; dir++) {
      // start from a driven pattern so a stale output can't pass by accident
      _fill(states, PWM_PHASE_PWM);
      _check(!trapezoidal_get_phase_states(hall, dir != 0U, states), "invalid returns false", hall);
      _check(_states_equal(states, all_hiz), "invalid floats every phase", hall);
    }
  }

  _check(!trapezoidal_get_phase_states(5U, false, NULL), "null output returns false", 5U);
}

static void _test_one_of_each(void) {
  PwmPhaseState_t states[NUM_MOTOR_PHASES];

  for (uint8_t hall = 1U; hall < 7U; hall++) {
    for (uint32_t dir = 0U; dir < 2U; dir++) {
      uint32_t count[NUM_PWM_PHASE_STATES] = {0U};

      trapezoidal_get_phase_states(hall, dir != 0U, states);
      for (uint32_t i = 0U; i < (uint32_t)NUM_MOTOR_PHASES; i++) {
        count[states[i]]++;
      }

      _check(count[PWM_PHASE_PWM] == 1U && count[PWM_PHASE_LOW] == 1U && count[PWM_PHASE_HIZ] == 1U,
             "one PWM, one LOW, one floating", hall);
    }
  }
}

static void _test_neighbours(void) {
  PwmPhaseState_t now[NUM_MOTOR_PHASES];
  PwmPhaseState_t next[NUM_MOTOR_PHASES];

  // each 60 degree commutation moves one end of the current path, so exactly one phase keeps its state
  for (uint32_t s = 0U; s < TRAPEZOIDAL_NUM_STEPS; s++) {
    uint8_t hall = forward_steps[s].hall;
    uint8_t hall_next = forward_steps[(s + 1U) % TRAPEZOIDAL_NUM_STEPS].hall;

    for (uint32_t dir = 0U; dir < 2U; dir++) {
      uint32_t same = 0U;

      trapezoidal_get_phase_states(hall, dir != 0U, now);
      trapezoidal_get_phase_states(hall_next, dir != 0U, next);
      for (uint32_t i = 0U; i < (uint32_t)NUM_MOTOR_PHASES; i++) {
        same += (now[i] == next[i]) ? 1U : 0U;
      }

      _check(same == 1U, "one phase unchanged into the next step", hall);
    }
  }
}

static void _run(const char *name, void (*test)(void)) {
  uint32_t failed_before = checks_failed;

  test();
  printf("%-14s %s\n", name, (checks_failed == failed_before) ? "pass" : "FAIL");
}

int main(void) {
  _print_table();

  _run("forward", _test_forward);
  _run("reverse", _test_reverse);
  _run("invalid", _test_invalid);
  _run("one of each", _test_one_of_each);
  _run("neighbours", _test_neighbours);

  printf("\n%u of %u checks passed\n", (unsigned)(checks_run - checks_failed), (unsigned)checks_run);

  return (checks_failed == 0U) ? 0 : 1;
}

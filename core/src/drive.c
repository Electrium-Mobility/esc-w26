/*******************************************************************************************************************************
 * @file   drive.c
 *
 * @brief  Source file for the open-loop 6-step drive
 *
 * @date   2026-12-06
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Inter-component Headers */
#include "board_config.h"
#include "fault.h"
#include "gpio.h"
#include "pwm.h"
#include "trapezoidal.h"

/* Intra-component Headers */
#include "drive.h"

/*******************************************************************************************************************************
 * Private defines and enums
 *******************************************************************************************************************************/

/* 10 %/s, so the speed and back-EMF build with the duty */
#define DRIVE_RAMP_PER_MS 0.0001f

/*******************************************************************************************************************************
 * Private Variables
 *******************************************************************************************************************************/

static volatile bool running = false;
static volatile bool hall_fault = false;

/* The hall interrupt reads these, so they only change while stopped */
static volatile bool reverse = false;
static volatile uint8_t mapping = 0U;

static float duty_target = 0.0f;
static float duty = 0.0f;
static uint32_t last_ms = 0U;

/*******************************************************************************************************************************
 * Function Definitions
 *******************************************************************************************************************************/

static uint8_t _drive_map_step(uint8_t hall) {
  uint8_t step = trapezoidal_hall_to_step(hall);

  if (step >= TRAPEZOIDAL_NUM_STEPS) {
    return TRAPEZOIDAL_STEP_INVALID;
  }

  // mirroring the order is the same as swapping two motor wires
  if (mapping >= TRAPEZOIDAL_NUM_STEPS) {
    step = (uint8_t)((TRAPEZOIDAL_NUM_STEPS - step) % TRAPEZOIDAL_NUM_STEPS);
  }

  return (uint8_t)((step + mapping) % TRAPEZOIDAL_NUM_STEPS);
}

static void _drive_commutate(uint8_t hall) {
  PwmPhaseState_t states[NUM_MOTOR_PHASES];

  if (!trapezoidal_get_step_states(_drive_map_step(hall), reverse, states)) {
    // states come back all floating, so a racing enable still drives nothing
    running = false;
    hall_fault = true;
    hal_pwm_disable_outputs();
  }

  hal_pwm_set_phase_states(states);
}

// runs in the hall interrupt, so the phases switch on the edge itself
static void _drive_on_hall(uint8_t hall) {
  if (running) {
    _drive_commutate(hall);
  }
}

static void _drive_start(void) {
  uint8_t hall;

  running = true;

  // an edge can land between the read and the write, so repeat until the reading holds
  do {
    hall = hal_gpio_get_hall_state();
    _drive_commutate(hall);
  } while (running && (hall != hal_gpio_get_hall_state()));

  if (running) {
    hal_pwm_enable_outputs();
  }
}

static bool _drive_stopped(void) {
  return !running && !(duty_target > 0.0f);
}

void drive_init(uint32_t now_ms) {
  last_ms = now_ms;
  drive_stop();
  hal_gpio_set_hall_callback(_drive_on_hall);
}

void drive_update(uint32_t now_ms) {
  float step = DRIVE_RAMP_PER_MS * (float)(now_ms - last_ms);

  last_ms = now_ms;

  // the break or an invalid hall already cut the outputs, so catch up with them
  if (running && (hall_fault || !hal_pwm_outputs_enabled())) {
    drive_stop();
    return;
  }

  if (duty < duty_target) {
    duty = ((duty + step) < duty_target) ? (duty + step) : duty_target;
  } else if (duty > duty_target) {
    duty = ((duty - step) > duty_target) ? (duty - step) : duty_target;
  }

  hal_pwm_set_duty(duty);

  if (!running && (duty > 0.0f)) {
    _drive_start();
  } else if (running && !(duty > 0.0f)) {
    drive_stop();
  }
}

bool drive_set_duty(float duty_cmd) {
  // also catches NaN
  if (!(duty_cmd > 0.0f)) {
    duty_target = 0.0f;
    return true;
  }

  if (hall_fault || hal_fault_is_active() || (trapezoidal_hall_to_step(hal_gpio_get_hall_state()) >= TRAPEZOIDAL_NUM_STEPS)) {
    return false;
  }

  duty_target = (duty_cmd > BOARD_PWM_MAX_DUTY) ? BOARD_PWM_MAX_DUTY : duty_cmd;
  return true;
}

void drive_stop(void) {
  const PwmPhaseState_t off[NUM_MOTOR_PHASES] = {PWM_PHASE_HIZ, PWM_PHASE_HIZ, PWM_PHASE_HIZ};

  // cleared first so the hall interrupt can't drive a phase again
  running = false;
  hal_pwm_disable_outputs();
  hal_pwm_set_phase_states(off);

  duty_target = 0.0f;
  duty = 0.0f;
  hal_pwm_set_duty(0.0f);
}

bool drive_set_reverse(bool reverse_cmd) {
  if (!_drive_stopped()) {
    return false;
  }

  reverse = reverse_cmd;
  return true;
}

bool drive_set_mapping(uint8_t mapping_cmd) {
  if (!_drive_stopped() || (mapping_cmd >= DRIVE_NUM_MAPPINGS)) {
    return false;
  }

  mapping = mapping_cmd;
  return true;
}

uint8_t drive_get_mapped_step(uint8_t hall) {
  return _drive_map_step(hall);
}

bool drive_clear_fault(void) {
  if (!_drive_stopped()) {
    return false;
  }

  hall_fault = false;
  hal_fault_clear();
  return !hal_fault_is_active();
}

bool drive_is_running(void) {
  return running;
}

void drive_get_status(DriveStatus_t *status) {
  if (status == NULL) {
    return;
  }

  status->duty_target = duty_target;
  status->duty = duty;
  status->running = running;
  status->reverse = reverse;
  status->hall_fault = hall_fault;
  status->mapping = mapping;
  status->hall = hal_gpio_get_hall_state();
}

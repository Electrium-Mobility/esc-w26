#pragma once

/*******************************************************************************************************************************
 * @file   board_config.h
 *
 * @brief  Header file for the board configuration constants
 *
 * @date   2026-12-04
 * @author Leopoldo Mendoza
 *******************************************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */

/* Intra-component Headers */

/**
 * @defgroup BoardConfig Board configuration
 * @brief    Board constants from the schematics and the STSPIN32G4 datasheet
 * @{
 */

/*******************************************************************************************************************************
 * Private defines and enums
 *******************************************************************************************************************************/

/* Clocks and timing */
#define BOARD_HSE_FREQ_HZ 32000000U /* X1 */
#define BOARD_SYSCLK_FREQ_HZ 170000000U
#define BOARD_PWM_FREQ_HZ 20000U
#define BOARD_PWM_MAX_DUTY 0.85f /* low side on >= 15 % so the bootstrap caps refill */
#define BOARD_DRIVER_MIN_DEADTIME_NS 150U /* DS13630 tDT, driver adds it itself when DTMIN = 1 */

/* ADC */
#define BOARD_ADC_VREF_V 3.3f
#define BOARD_ADC_COUNTS 4096U

/* Phase current sense, low-side shunts into the internal opamps (inverting PGA) */
#define BOARD_SHUNT_OHM 0.001f /* R22-R24 */
#define BOARD_CURRENT_AMP_GAIN 63.0f
#define BOARD_CURRENT_BIAS_V 1.65f /* nominal, calibrate offset at boot */
#define BOARD_CURRENT_A_PER_V (1.0f / (BOARD_CURRENT_AMP_GAIN * BOARD_SHUNT_OHM))

/* Bus and phase voltage dividers */
#define BOARD_VBUS_DIV_TOP_OHM 118000.0f
#define BOARD_VBUS_DIV_BOT_OHM 4700.0f
#define BOARD_VBUS_V_PER_V ((BOARD_VBUS_DIV_TOP_OHM + BOARD_VBUS_DIV_BOT_OHM) / BOARD_VBUS_DIV_BOT_OHM)
#define BOARD_VPHASE_DIV_TOP_OHM 44200.0f
#define BOARD_VPHASE_DIV_BOT_OHM 2200.0f
#define BOARD_VPHASE_V_PER_V ((BOARD_VPHASE_DIV_TOP_OHM + BOARD_VPHASE_DIV_BOT_OHM) / BOARD_VPHASE_DIV_BOT_OHM)

/* Board NTC (TH1) and throttle divider */
#define BOARD_NTC_R25_OHM 10000.0f
#define BOARD_NTC_BETA_K 3455.0f
#define BOARD_NTC_BIAS_OHM 4700.0f /* R9 */
#define BOARD_THROTTLE_DIV_RATIO 0.5f

/* Power and hardware limits */
#define BOARD_VBUS_NOMINAL_V 36.0f
#define BOARD_VBUS_HW_MAX_V 60.0f /* reverse polarity PMOS, not a trip level */
#define BOARD_CURRENT_HW_MAX_A 15.0f

/* Bench motor (Phidgets DCM4100) */
#define MOTOR_POLE_PAIRS 4U
#define MOTOR_RATED_V 24.0f
#define MOTOR_RATED_A 3.5f

// TODO: OV/UV trips, throttle window, hall mapping. Need bench values first

/** @} */

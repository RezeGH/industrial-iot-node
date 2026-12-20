/**
 * @file alarm_logic.h
 * @brief Alarm state machine inspired by ISA-18.2 (pure logic, unit-tested on host).
 *
 *            condition                 condition cleared
 *   NORMAL ------------> ACTIVE_UNACK ------------------> RTN_UNACK
 *     ^                     |  ack                          |  ack      | condition again
 *     |  condition cleared  v                               v           v
 *     +---------------- ACTIVE_ACK                       NORMAL    ACTIVE_UNACK
 */
#pragma once

#include <stdbool.h>

typedef enum {
    ALM_NORMAL = 0,     /**< no condition, nothing to acknowledge */
    ALM_ACTIVE_UNACK,   /**< condition present, operator not yet aware */
    ALM_ACTIVE_ACK,     /**< condition present, acknowledged */
    ALM_RTN_UNACK,      /**< condition gone ("return to normal") but never acknowledged */
} alarm_state_t;

/** Next state when the alarm condition is evaluated. */
alarm_state_t alarm_step(alarm_state_t state, bool condition);

/** Next state when the operator acknowledges. */
alarm_state_t alarm_acknowledge(alarm_state_t state);

/** True if the alarm still needs operator attention (lamp blinking / buzzer). */
bool alarm_is_unacknowledged(alarm_state_t state);

/**
 * Threshold with hysteresis, to avoid alarm chattering around the set point.
 * High alarm: raised above set_point, cleared below set_point - hysteresis.
 * Low alarm:  raised below set_point, cleared above set_point + hysteresis.
 */
bool alarm_threshold(bool currently_active, float value, float set_point,
                     float hysteresis, bool high_alarm);

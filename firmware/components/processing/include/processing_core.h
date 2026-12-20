/**
 * @file processing_core.h
 * @brief Pure signal-conditioning functions (no RTOS, no hardware).
 *
 * Everything here is deterministic and unit-tested on the host (see /tests).
 */
#pragma once

#include <stdbool.h>

#ifndef FILTER_LEN
#define FILTER_LEN 8
#endif

/* NAMUR NE43: a healthy 4-20 mA transmitter stays within 3.8 - 20.5 mA. */
#define NAMUR_MIN_MA 3.8f
#define NAMUR_MAX_MA 20.5f

/** Moving-average filter with a fixed-size ring buffer. */
typedef struct {
    float buf[FILTER_LEN];
    int   idx;
    int   count;
    float sum;
} moving_avg_t;

void  mavg_init(moving_avg_t *f);
float mavg_push(moving_avg_t *f, float x);

/** Voltage across the shunt (mV) to loop current (mA). */
float mv_to_current_ma(int mv, float shunt_ohms);

/** True if the loop current is inside the NAMUR NE43 healthy band. */
bool  current_is_valid(float current_ma);

/** 4-20 mA to engineering units, clamped to [0, range]. */
float current_to_value(float current_ma, float range);

/** Linear scaling of a voltage to 0-100 %, clamped. */
float mv_to_percent(int mv, int mv_at_0, int mv_at_100);

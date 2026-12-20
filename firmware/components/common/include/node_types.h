/**
 * @file node_types.h
 * @brief Data types exchanged between tasks through FreeRTOS queues.
 *
 * Kept free of ESP-IDF includes so the pure logic can be unit-tested on a PC.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

/** Fault flags (one bit per detected problem). */
typedef enum {
    FAULT_NONE           = 0,
    FAULT_PRESSURE_LOOP  = 1 << 0,  /**< 4-20 mA loop out of NAMUR NE43 range (wire break / short) */
    FAULT_DHT11          = 1 << 1,  /**< temperature / humidity sensor not answering */
    FAULT_ACQ_STALLED    = 1 << 2,  /**< acquisition task stopped delivering samples */
} fault_flag_t;

/** Raw measurements produced by the acquisition task. */
typedef struct {
    int64_t timestamp_us;
    int     pressure_mv;
    int     light_mv;
    int     level_mv;
    float   temperature_c;
    float   humidity_pct;
    bool    dht_fault;      /**< set after DHT_MAX_CONSECUTIVE_ERR failed reads */
} raw_sample_t;

/** Filtered, scaled engineering values produced by the processing task. */
typedef struct {
    int64_t  timestamp_us;
    float    loop_current_ma;
    float    pressure_bar;
    float    level_pct;
    float    light_pct;
    float    temperature_c;
    float    humidity_pct;
    uint16_t fault_flags;   /**< combination of fault_flag_t */
} process_values_t;

/** Alarms monitored by the node. */
typedef enum {
    ALARM_PRESSURE_HIGH = 0,
    ALARM_LEVEL_LOW,
    ALARM_TEMP_HIGH,
    ALARM_SENSOR_FAULT,
    ALARM_COUNT
} alarm_id_t;

/**
 * @file process_image.h
 * @brief Thread-safe snapshot of the node state (values, alarms, health).
 *
 * Written by the processing and alarm tasks, read by the health task and,
 * later, by the Modbus TCP server. Access is protected by a mutex.
 */
#pragma once

#include "node_types.h"

typedef struct {
    process_values_t values;
    uint16_t alarm_active_bits;   /**< bit n = alarm n condition present */
    uint16_t alarm_unack_bits;    /**< bit n = alarm n waiting for acknowledgement */
    uint32_t samples_processed;
    uint32_t queue_overruns;
} process_image_t;

void process_image_init(void);
void process_image_set_values(const process_values_t *values);
void process_image_set_alarms(uint16_t active_bits, uint16_t unack_bits);
void process_image_count_overrun(void);
void process_image_get(process_image_t *out);

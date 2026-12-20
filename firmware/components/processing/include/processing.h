/**
 * @file processing.h
 * @brief Processing task: filtering, scaling and sensor diagnostics.
 */
#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

/**
 * Starts the processing task.
 * @param in_queue   raw_sample_t from the acquisition task
 * @param out_queue  process_values_t for the alarm task
 */
void processing_start(QueueHandle_t in_queue, QueueHandle_t out_queue);

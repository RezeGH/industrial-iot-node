/**
 * @file sensors.h
 * @brief Acquisition layer: ADC channels, water level sensor, DHT11.
 */
#pragma once

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

/** Initializes the ADC (with calibration) and the digital sensor pins. */
esp_err_t sensors_init(void);

/**
 * Starts the acquisition task. It samples every ACQ_PERIOD_MS and pushes
 * a raw_sample_t into @p out_queue.
 */
void sensors_start(QueueHandle_t out_queue);

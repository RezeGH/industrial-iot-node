/**
 * @file alarm.h
 * @brief Alarm task: evaluates set points, drives the lamp and the buzzer,
 *        handles operator acknowledgement (BOOT button).
 */
#pragma once

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

esp_err_t alarm_init(void);

/** @param in_queue process_values_t from the processing task */
void alarm_start(QueueHandle_t in_queue);

/**
 * Requests an acknowledgement of all alarms from another task
 * (e.g. a remote command received over Modbus). Thread-safe.
 */
void alarm_request_ack(void);

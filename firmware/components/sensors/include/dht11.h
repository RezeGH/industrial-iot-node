/**
 * @file dht11.h
 * @brief Minimal DHT11 single-wire driver (no external library).
 */
#pragma once

#include "driver/gpio.h"
#include "esp_err.h"

/** Configures the pin as open-drain with pull-up (bus idle high). */
esp_err_t dht11_init(gpio_num_t pin);

/**
 * Reads one measurement.
 * @return ESP_OK, ESP_ERR_TIMEOUT (no answer) or ESP_ERR_INVALID_CRC (bad checksum).
 */
esp_err_t dht11_read(gpio_num_t pin, float *temperature_c, float *humidity_pct);

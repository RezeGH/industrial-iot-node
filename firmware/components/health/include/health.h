/**
 * @file health.h
 * @brief Health supervision: heartbeat LED, resources and diagnostics report.
 */
#pragma once

#include "esp_err.h"

esp_err_t health_init(void);
void      health_start(void);

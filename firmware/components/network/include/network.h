/**
 * @file network.h
 * @brief Wi-Fi station with automatic reconnection.
 *
 * The control loop (acquisition, processing, alarms) never depends on the
 * network: if Wi-Fi drops, the node keeps measuring and alarming locally.
 */
#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"

/** Starts Wi-Fi in station mode (non-blocking). Credentials come from menuconfig. */
esp_err_t network_start(void);

/** Blocks until an IP address is obtained or @p timeout expires. */
bool network_wait_connected(TickType_t timeout);

/** True while the node has an IP address. */
bool network_is_connected(void);

/** Network interface used by the Modbus TCP server. */
esp_netif_t *network_netif(void);

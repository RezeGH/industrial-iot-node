/**
 * Industrial IoT acquisition node - ESP32-C3
 *
 *   acquisition --(raw_sample_t)--> processing --(process_values_t)--> alarm
 *                                        |                                |
 *                                        +-------> process image <--------+
 *                                                       ^
 *                                         health task --+--> Modbus TCP server (Wi-Fi)
 *
 * Every control task is registered to the Task Watchdog: if one of them hangs,
 * the chip resets into a known safe state. The control loop starts before the
 * network and never depends on it: losing Wi-Fi does not stop local alarms.
 */
#include "alarm.h"
#include "board_config.h"
#include "health.h"
#include "modbus_server.h"
#include "network.h"
#include "node_types.h"
#include "process_image.h"
#include "processing.h"
#include "sensors.h"

#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

static const char *TAG = "main";

static const char *reset_reason_str(esp_reset_reason_t r)
{
    switch (r) {
    case ESP_RST_POWERON:  return "power-on";
    case ESP_RST_SW:       return "software";
    case ESP_RST_PANIC:    return "panic";
    case ESP_RST_TASK_WDT: return "task watchdog";
    case ESP_RST_INT_WDT:  return "interrupt watchdog";
    case ESP_RST_BROWNOUT: return "brownout";
    default:               return "other";
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Industrial IoT node v%s - reset reason: %s", APP_VERSION,
             reset_reason_str(esp_reset_reason()));

    process_image_init();

    QueueHandle_t q_raw     = xQueueCreate(4, sizeof(raw_sample_t));
    QueueHandle_t q_process = xQueueCreate(4, sizeof(process_values_t));
    configASSERT(q_raw && q_process);

    ESP_ERROR_CHECK(sensors_init());
    ESP_ERROR_CHECK(alarm_init());
    ESP_ERROR_CHECK(health_init());

    /* Priorities: acquisition (6) > processing (5) > alarm (4) > health (2) */
    alarm_start(q_process);
    processing_start(q_raw, q_process);
    sensors_start(q_raw);
    health_start();
    ESP_LOGI(TAG, "control tasks started");

    /* Communication last: a network failure must never block the control loop. */
    if (network_start() == ESP_OK) {
        modbus_server_start();
    } else {
        ESP_LOGE(TAG, "Wi-Fi init failed: running in local mode only");
    }
}

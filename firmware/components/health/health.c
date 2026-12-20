#include "health.h"

#include "board_config.h"
#include "process_image.h"

#include "esp_check.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "health";

esp_err_t health_init(void)
{
    const gpio_config_t led = {
        .pin_bit_mask = 1ULL << PIN_GREEN_LED,
        .mode         = GPIO_MODE_OUTPUT,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&led), TAG, "heartbeat LED");
    gpio_set_level(PIN_GREEN_LED, 0);
    return ESP_OK;
}

static void health_task(void *arg)
{
    (void)arg;
    bool            led = false;
    uint32_t        half_periods = 0;
    process_image_t img;

    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));

    for (;;) {
        esp_task_wdt_reset();

        led = !led;
        gpio_set_level(PIN_GREEN_LED, led);   /* blinking green = firmware alive */

        if (++half_periods % 20 == 0) {         /* report every 10 s */
            process_image_get(&img);
            ESP_LOGI(TAG, "uptime=%lus | samples=%lu | overruns=%lu | alarms active=0x%02x unack=0x%02x | heap free=%lu B (min %lu B)",
                     (unsigned long)(esp_timer_get_time() / 1000000),
                     (unsigned long)img.samples_processed,
                     (unsigned long)img.queue_overruns,
                     img.alarm_active_bits, img.alarm_unack_bits,
                     (unsigned long)esp_get_free_heap_size(),
                     (unsigned long)esp_get_minimum_free_heap_size());
        }

        vTaskDelay(pdMS_TO_TICKS(HEALTH_PERIOD_MS / 2));
    }
}

void health_start(void)
{
    xTaskCreate(health_task, "health", 3072, NULL, 2, NULL);
}

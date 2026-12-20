#include "dht11.h"

#include <string.h>
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* The 40-bit frame lasts ~4 ms and bit timing is in tens of microseconds,
 * so interrupts are masked while it is being sampled. */
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

/** Waits while the line stays at @p level. Returns the time spent (us), or -1 on timeout. */
static int wait_while(gpio_num_t pin, int level, int timeout_us)
{
    const int64_t start = esp_timer_get_time();
    while (gpio_get_level(pin) == level) {
        if (esp_timer_get_time() - start > timeout_us) {
            return -1;
        }
    }
    return (int)(esp_timer_get_time() - start);
}

esp_err_t dht11_init(gpio_num_t pin)
{
    const gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << pin,
        .mode         = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&cfg);
    if (err == ESP_OK) {
        gpio_set_level(pin, 1);   /* release the bus */
    }
    return err;
}

esp_err_t dht11_read(gpio_num_t pin, float *temperature_c, float *humidity_pct)
{
    uint8_t data[5];
    memset(data, 0, sizeof(data));

    /* Start signal: host pulls the line low for at least 18 ms. */
    gpio_set_level(pin, 0);
    vTaskDelay(pdMS_TO_TICKS(20));

    esp_err_t result = ESP_OK;
    portENTER_CRITICAL(&s_mux);
    gpio_set_level(pin, 1);                                 /* release, sensor answers after 20-40 us */

    if (wait_while(pin, 1, 100) < 0 ||                      /* wait for sensor to pull low  */
        wait_while(pin, 0, 120) < 0 ||                      /* ~80 us low response          */
        wait_while(pin, 1, 120) < 0) {                      /* ~80 us high response         */
        result = ESP_ERR_TIMEOUT;
    } else {
        for (int i = 0; i < 40; i++) {
            if (wait_while(pin, 0, 100) < 0) {              /* ~50 us low before each bit   */
                result = ESP_ERR_TIMEOUT;
                break;
            }
            const int high_us = wait_while(pin, 1, 120);    /* 26-28 us = 0, ~70 us = 1     */
            if (high_us < 0) {
                result = ESP_ERR_TIMEOUT;
                break;
            }
            data[i / 8] <<= 1;
            if (high_us > 45) {
                data[i / 8] |= 1;
            }
        }
    }
    portEXIT_CRITICAL(&s_mux);

    if (result != ESP_OK) {
        return result;
    }

    const uint8_t checksum = (uint8_t)(data[0] + data[1] + data[2] + data[3]);
    if (checksum != data[4]) {
        return ESP_ERR_INVALID_CRC;
    }

    *humidity_pct  = data[0] + data[1] * 0.1f;
    *temperature_c = data[2] + (data[3] & 0x7F) * 0.1f;
    if (data[3] & 0x80) {
        *temperature_c = -*temperature_c;                   /* negative temperatures */
    }
    /* Plausibility check: a corrupted frame can still pass the 8-bit checksum.
     * DHT11 range is 0-50 C and 20-90 %RH, anything far outside is rejected. */
    if (*temperature_c < 0.0f || *temperature_c > 60.0f || *humidity_pct > 100.0f) {
        return ESP_ERR_INVALID_RESPONSE;
    }
    return ESP_OK;
}

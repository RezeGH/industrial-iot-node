#include "sensors.h"

#include "board_config.h"
#include "dht11.h"
#include "node_types.h"
#include "process_image.h"

#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/task.h"

static const char *TAG = "sensors";

static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t         s_cali;
static bool                      s_cali_ok;

static esp_err_t config_channel(adc_channel_t ch)
{
    const adc_oneshot_chan_cfg_t cfg = {
        .atten    = ADC_ATTEN_DB_12,        /* ~0-2500 mV usable range on ESP32-C3 */
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    return adc_oneshot_config_channel(s_adc, ch, &cfg);
}

/** Averaged, calibrated reading in millivolts (-1 on error). */
static int read_mv(adc_channel_t ch)
{
    int sum = 0;
    for (int i = 0; i < ADC_OVERSAMPLING; i++) {
        int raw = 0;
        if (adc_oneshot_read(s_adc, ch, &raw) != ESP_OK) {
            return -1;
        }
        sum += raw;
    }
    const int raw_avg = sum / ADC_OVERSAMPLING;

    if (s_cali_ok) {
        int mv = 0;
        if (adc_cali_raw_to_voltage(s_cali, raw_avg, &mv) == ESP_OK) {
            return mv;
        }
    }
    return raw_avg * 2500 / 4095;           /* rough fallback without calibration */
}

/** The water sensor is only powered while measuring, to slow down electrode corrosion. */
static int read_level_mv(void)
{
    gpio_set_level(PIN_LEVEL_POWER, 1);
    vTaskDelay(pdMS_TO_TICKS(10));          /* let the output settle */
    const int mv = read_mv(PIN_LEVEL_ADC_CH);
    gpio_set_level(PIN_LEVEL_POWER, 0);
    return mv;
}

esp_err_t sensors_init(void)
{
    const adc_oneshot_unit_init_cfg_t unit_cfg = { .unit_id = ADC_UNIT_1 };
    ESP_RETURN_ON_ERROR(adc_oneshot_new_unit(&unit_cfg, &s_adc), TAG, "ADC unit init failed");
    ESP_RETURN_ON_ERROR(config_channel(PIN_PRESSURE_ADC_CH), TAG, "pressure channel");
    ESP_RETURN_ON_ERROR(config_channel(PIN_LIGHT_ADC_CH), TAG, "light channel");
    ESP_RETURN_ON_ERROR(config_channel(PIN_LEVEL_ADC_CH), TAG, "level channel");

    const adc_cali_curve_fitting_config_t cali_cfg = {
        .unit_id  = ADC_UNIT_1,
        .atten    = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    s_cali_ok = (adc_cali_create_scheme_curve_fitting(&cali_cfg, &s_cali) == ESP_OK);
    if (!s_cali_ok) {
        ESP_LOGW(TAG, "ADC calibration unavailable, using uncalibrated conversion");
    }

    const gpio_config_t level_pwr = {
        .pin_bit_mask = 1ULL << PIN_LEVEL_POWER,
        .mode         = GPIO_MODE_OUTPUT,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&level_pwr), TAG, "level power pin");
    gpio_set_level(PIN_LEVEL_POWER, 0);

    ESP_RETURN_ON_ERROR(dht11_init(PIN_DHT11), TAG, "DHT11 pin");
    ESP_LOGI(TAG, "sensors ready (ADC calibration: %s)", s_cali_ok ? "yes" : "no");
    return ESP_OK;
}

static void acquisition_task(void *arg)
{
    QueueHandle_t out = (QueueHandle_t)arg;
    raw_sample_t  sample = {0};
    int           dht_errors = 0;
    TickType_t    last_dht = 0;
    TickType_t    last_wake = xTaskGetTickCount();

    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));

    for (;;) {
        sample.timestamp_us = esp_timer_get_time();
        sample.pressure_mv  = read_mv(PIN_PRESSURE_ADC_CH);
        sample.light_mv     = read_mv(PIN_LIGHT_ADC_CH);
        sample.level_mv     = read_level_mv();

        /* DHT11 is slow: read it at its own pace, keep the last good value in between. */
        if (xTaskGetTickCount() - last_dht >= pdMS_TO_TICKS(DHT_PERIOD_MS)) {
            last_dht = xTaskGetTickCount();
            float t = 0.0f, h = 0.0f;
            const esp_err_t err = dht11_read(PIN_DHT11, &t, &h);
            if (err == ESP_OK) {
                sample.temperature_c = t;
                sample.humidity_pct  = h;
                dht_errors = 0;
            } else {
                dht_errors++;
                if (dht_errors == 1 || dht_errors % 30 == 0) {   /* first failure, then once a minute */
                    ESP_LOGW(TAG, "DHT11 read failed (%s), %d in a row", esp_err_to_name(err), dht_errors);
                }
            }
            sample.dht_fault = (dht_errors >= DHT_MAX_CONSECUTIVE_ERR);
        }

        if (xQueueSend(out, &sample, 0) != pdTRUE) {
            process_image_count_overrun();  /* consumer too slow: count it, never block acquisition */
        }

        esp_task_wdt_reset();
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(ACQ_PERIOD_MS));   /* fixed period, no drift */
    }
}

void sensors_start(QueueHandle_t out_queue)
{
    xTaskCreate(acquisition_task, "acquisition", 4096, out_queue, 6, NULL);
}

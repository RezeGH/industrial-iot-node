#include "processing.h"

#include <stdio.h>

#include "board_config.h"
#include "node_types.h"
#include "process_image.h"
#include "processing_core.h"

#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/task.h"

static const char *TAG = "processing";

typedef struct {
    QueueHandle_t in;
    QueueHandle_t out;
} processing_ctx_t;

static processing_ctx_t s_ctx;

static void processing_task(void *arg)
{
    processing_ctx_t *ctx = (processing_ctx_t *)arg;
    moving_avg_t f_pressure, f_level, f_light;
    mavg_init(&f_pressure);
    mavg_init(&f_level);
    mavg_init(&f_light);

    process_values_t pv = {0};
    raw_sample_t     raw;
    uint32_t         n = 0;

    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));

    for (;;) {
        esp_task_wdt_reset();

        if (xQueueReceive(ctx->in, &raw, pdMS_TO_TICKS(PROCESSING_TIMEOUT_MS)) != pdTRUE) {
            /* No sample in time: keep last values but flag the problem. */
            pv.fault_flags |= FAULT_ACQ_STALLED;
            pv.timestamp_us = esp_timer_get_time();
            ESP_LOGE(TAG, "no sample for %d ms: acquisition stalled", PROCESSING_TIMEOUT_MS);
            process_image_set_values(&pv);
            xQueueSend(ctx->out, &pv, 0);
            continue;
        }

        uint16_t faults = FAULT_NONE;

        /* Pressure: simulated 4-20 mA transmitter with NAMUR NE43 diagnostics. */
        pv.loop_current_ma = mavg_push(&f_pressure, mv_to_current_ma(raw.pressure_mv, SHUNT_OHMS));
        if (current_is_valid(pv.loop_current_ma)) {
            pv.pressure_bar = current_to_value(pv.loop_current_ma, PRESSURE_RANGE_BAR);
        } else {
            faults |= FAULT_PRESSURE_LOOP;      /* keep the last good pressure, mark it as bad */
        }

        pv.level_pct = mv_to_percent((int)mavg_push(&f_level, (float)raw.level_mv),
                                     LEVEL_EMPTY_MV, LEVEL_FULL_MV);
        pv.light_pct = mv_to_percent((int)mavg_push(&f_light, (float)raw.light_mv),
                                     LIGHT_DARK_MV, LIGHT_BRIGHT_MV);

        pv.temperature_c = raw.temperature_c;
        pv.humidity_pct  = raw.humidity_pct;
        if (raw.dht_fault) {
            faults |= FAULT_DHT11;
        }

        pv.fault_flags  = faults;
        pv.timestamp_us = raw.timestamp_us;

        process_image_set_values(&pv);
        if (xQueueSend(ctx->out, &pv, 0) != pdTRUE) {
            process_image_count_overrun();
        }

        if (++n % (1000 / ACQ_PERIOD_MS) == 0) {   /* log once per second */
            char p_txt[8];
            if (pv.fault_flags & FAULT_PRESSURE_LOOP) {
                snprintf(p_txt, sizeof(p_txt), "  BAD");   /* never display a frozen value as if it were valid */
            } else {
                snprintf(p_txt, sizeof(p_txt), "%5.2f", pv.pressure_bar);
            }
            ESP_LOGI(TAG, "P=%s bar (%5.2f mA) | level=%5.1f %% | light=%5.1f %% | T=%4.1f C RH=%4.1f %% | faults=0x%02x",
                     p_txt, pv.loop_current_ma, pv.level_pct, pv.light_pct,
                     pv.temperature_c, pv.humidity_pct, pv.fault_flags);
        }
    }
}

void processing_start(QueueHandle_t in_queue, QueueHandle_t out_queue)
{
    s_ctx.in  = in_queue;
    s_ctx.out = out_queue;
    xTaskCreate(processing_task, "processing", 4096, &s_ctx, 5, NULL);
}

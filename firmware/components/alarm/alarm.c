#include "alarm.h"

#include "alarm_logic.h"
#include "board_config.h"
#include "node_types.h"
#include "process_image.h"

#include "esp_check.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "freertos/task.h"

static const char *TAG = "alarm";

static const char *const ALARM_NAMES[ALARM_COUNT] = {
    [ALARM_PRESSURE_HIGH] = "PRESSURE HIGH",
    [ALARM_LEVEL_LOW]     = "LEVEL LOW",
    [ALARM_TEMP_HIGH]     = "TEMPERATURE HIGH",
    [ALARM_SENSOR_FAULT]  = "SENSOR FAULT",
};

static alarm_state_t s_state[ALARM_COUNT];
static bool          s_condition[ALARM_COUNT];
static volatile bool s_remote_ack;      /* set by another task, consumed by the alarm task */

void alarm_request_ack(void)
{
    s_remote_ack = true;
}

esp_err_t alarm_init(void)
{
    const gpio_config_t outputs = {
        .pin_bit_mask = (1ULL << PIN_RED_LED) | (1ULL << PIN_BUZZER),
        .mode         = GPIO_MODE_OUTPUT,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&outputs), TAG, "outputs");
    gpio_set_level(PIN_RED_LED, 0);
    gpio_set_level(PIN_BUZZER, 0);

    const gpio_config_t button = {
        .pin_bit_mask = 1ULL << PIN_ACK_BUTTON,
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&button), TAG, "ack button");
    return ESP_OK;
}

/** Updates every alarm condition from the latest process values. */
static void evaluate(const process_values_t *pv)
{
    /* A measurement flagged as bad must not raise (or clear) a process alarm: hold it. */
    if (!(pv->fault_flags & (FAULT_PRESSURE_LOOP | FAULT_ACQ_STALLED))) {
        s_condition[ALARM_PRESSURE_HIGH] = alarm_threshold(s_condition[ALARM_PRESSURE_HIGH], pv->pressure_bar,
                                                           ALM_PRESSURE_HIGH_BAR, ALM_PRESSURE_HYST_BAR, true);
    }
    if (!(pv->fault_flags & FAULT_ACQ_STALLED)) {
        s_condition[ALARM_LEVEL_LOW] = alarm_threshold(s_condition[ALARM_LEVEL_LOW], pv->level_pct,
                                                       ALM_LEVEL_LOW_PCT, ALM_LEVEL_HYST_PCT, false);
    }
    if (!(pv->fault_flags & (FAULT_DHT11 | FAULT_ACQ_STALLED))) {
        s_condition[ALARM_TEMP_HIGH] = alarm_threshold(s_condition[ALARM_TEMP_HIGH], pv->temperature_c,
                                                       ALM_TEMP_HIGH_C, ALM_TEMP_HYST_C, true);
    }
    s_condition[ALARM_SENSOR_FAULT] = (pv->fault_flags != FAULT_NONE);

    for (int i = 0; i < ALARM_COUNT; i++) {
        const alarm_state_t before = s_state[i];
        s_state[i] = alarm_step(s_state[i], s_condition[i]);
        if (before == ALM_NORMAL && s_state[i] == ALM_ACTIVE_UNACK) {
            ESP_LOGW(TAG, "ALARM RAISED: %s", ALARM_NAMES[i]);
        } else if (before != s_state[i] && !s_condition[i]) {
            ESP_LOGI(TAG, "alarm cleared: %s", ALARM_NAMES[i]);
        }
    }
}

static void acknowledge_all(const char *source)
{
    for (int i = 0; i < ALARM_COUNT; i++) {
        s_state[i] = alarm_acknowledge(s_state[i]);
    }
    ESP_LOGI(TAG, "alarms acknowledged (%s)", source);
}

static void alarm_task(void *arg)
{
    QueueHandle_t    in = (QueueHandle_t)arg;
    process_values_t pv;
    int              button_low_cycles = 0;
    uint32_t         tick = 0;

    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));

    for (;;) {
        esp_task_wdt_reset();

        if (xQueueReceive(in, &pv, pdMS_TO_TICKS(ALARM_POLL_MS)) == pdTRUE) {
            evaluate(&pv);
        }

        /* Debounce: the button must stay pressed for 3 consecutive polls (~150 ms). */
        if (gpio_get_level(PIN_ACK_BUTTON) == 0) {
            if (++button_low_cycles == 3) {
                acknowledge_all("local button");
            }
        } else {
            button_low_cycles = 0;
        }

        if (s_remote_ack) {
            s_remote_ack = false;
            acknowledge_all("remote, Modbus");
        }

        uint16_t active = 0, unack = 0;
        for (int i = 0; i < ALARM_COUNT; i++) {
            if (s_state[i] == ALM_ACTIVE_UNACK || s_state[i] == ALM_ACTIVE_ACK) {
                active |= (uint16_t)(1u << i);
            }
            if (alarm_is_unacknowledged(s_state[i])) {
                unack |= (uint16_t)(1u << i);
            }
        }
        process_image_set_alarms(active, unack);

        /* Lamp: blinking = something to acknowledge, steady = active and acknowledged. */
        tick++;
        const bool blink_on = (tick / 5) % 2;     /* ~2 Hz with a 50 ms cycle */
        gpio_set_level(PIN_RED_LED, unack ? blink_on : (active != 0));
        gpio_set_level(PIN_BUZZER, (unack & active) != 0);   /* buzzer only while an unacknowledged alarm is active */
    }
}

void alarm_start(QueueHandle_t in_queue)
{
    xTaskCreate(alarm_task, "alarm", 4096, in_queue, 4, NULL);
}

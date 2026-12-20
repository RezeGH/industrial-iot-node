#include "modbus_server.h"

#include <math.h>
#include "alarm.h"
#include "esp_log.h"
#include "esp_modbus_slave.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "network.h"
#include "process_image.h"

static const char *TAG = "modbus";

#define IR_COUNT            14
#define HR_COUNT            4
#define REFRESH_PERIOD_MS   250
#define CMD_ACK_ALARMS      1

static uint16_t     s_input[IR_COUNT];
static uint16_t     s_holding[HR_COUNT];
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;   /* shared with the Modbus stack task */

static uint16_t scale_u16(float value, float factor)
{
    const long v = lroundf(value * factor);
    return (uint16_t)(v < 0 ? 0 : (v > 65535 ? 65535 : v));
}

static uint16_t scale_s16(float value, float factor)
{
    long v = lroundf(value * factor);
    v = v < -32768 ? -32768 : (v > 32767 ? 32767 : v);
    return (uint16_t)(int16_t)v;
}

/** Copies the process image into the input registers and executes pending commands. */
static void refresh(uint16_t heartbeat)
{
    process_image_t img;
    process_image_get(&img);

    uint16_t regs[IR_COUNT];
    const uint32_t uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);
    regs[0]  = scale_u16(img.values.pressure_bar, 100.0f);
    regs[1]  = scale_u16(img.values.loop_current_ma, 100.0f);
    regs[2]  = scale_u16(img.values.level_pct, 10.0f);
    regs[3]  = scale_u16(img.values.light_pct, 10.0f);
    regs[4]  = scale_s16(img.values.temperature_c, 10.0f);
    regs[5]  = scale_u16(img.values.humidity_pct, 10.0f);
    regs[6]  = img.values.fault_flags;
    regs[7]  = img.alarm_active_bits;
    regs[8]  = img.alarm_unack_bits;
    regs[9]  = (uint16_t)(uptime_s >> 16);
    regs[10] = (uint16_t)(uptime_s & 0xFFFF);
    regs[11] = (uint16_t)(img.samples_processed & 0xFFFF);
    regs[12] = (uint16_t)(img.queue_overruns & 0xFFFF);
    regs[13] = heartbeat;

    uint16_t command;
    portENTER_CRITICAL(&s_lock);
    for (int i = 0; i < IR_COUNT; i++) {
        s_input[i] = regs[i];
    }
    command = s_holding[0];
    s_holding[0] = 0;                       /* commands are one-shot */
    portEXIT_CRITICAL(&s_lock);

    if (command == CMD_ACK_ALARMS) {
        alarm_request_ack();
    } else if (command != 0) {
        ESP_LOGW(TAG, "unknown command %u ignored", command);
    }
}

static void modbus_task(void *arg)
{
    (void)arg;
    network_wait_connected(portMAX_DELAY);

    void *handler = NULL;
    ESP_ERROR_CHECK(mbc_slave_init_tcp(&handler));

    mb_communication_info_t comm = {0};
    comm.ip_mode      = MB_MODE_TCP;
    comm.slave_uid    = 1;
    comm.ip_port      = CONFIG_NODE_MODBUS_PORT;
    comm.ip_addr_type = MB_IPV4;
    comm.ip_addr      = NULL;               /* accept any client */
    comm.ip_netif_ptr = network_netif();
    ESP_ERROR_CHECK(mbc_slave_setup(&comm));

    mb_register_area_descriptor_t area = {
        .type = MB_PARAM_INPUT, .start_offset = 0, .address = s_input, .size = sizeof(s_input),
    };
    ESP_ERROR_CHECK(mbc_slave_set_descriptor(area));
    area.type    = MB_PARAM_HOLDING;
    area.address = s_holding;
    area.size    = sizeof(s_holding);
    ESP_ERROR_CHECK(mbc_slave_set_descriptor(area));

    ESP_ERROR_CHECK(mbc_slave_start());
    ESP_LOGI(TAG, "Modbus TCP server ready on port %d (unit id 1)", CONFIG_NODE_MODBUS_PORT);

    uint16_t heartbeat = 0;
    for (;;) {
        refresh(heartbeat++);
        vTaskDelay(pdMS_TO_TICKS(REFRESH_PERIOD_MS));
    }
}

void modbus_server_start(void)
{
    xTaskCreate(modbus_task, "modbus", 4096, NULL, 3, NULL);
}

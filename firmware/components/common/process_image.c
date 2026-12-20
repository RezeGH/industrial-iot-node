#include "process_image.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static process_image_t   s_image;
static SemaphoreHandle_t s_lock;

void process_image_init(void)
{
    memset(&s_image, 0, sizeof(s_image));
    s_lock = xSemaphoreCreateMutex();
    configASSERT(s_lock);
}

void process_image_set_values(const process_values_t *values)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_image.values = *values;
    s_image.samples_processed++;
    xSemaphoreGive(s_lock);
}

void process_image_set_alarms(uint16_t active_bits, uint16_t unack_bits)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_image.alarm_active_bits = active_bits;
    s_image.alarm_unack_bits  = unack_bits;
    xSemaphoreGive(s_lock);
}

void process_image_count_overrun(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_image.queue_overruns++;
    xSemaphoreGive(s_lock);
}

void process_image_get(process_image_t *out)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    *out = s_image;
    xSemaphoreGive(s_lock);
}

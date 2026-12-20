/**
 * @file board_config.h
 * @brief Pin mapping and tuning parameters for the ESP32-C3-DevKitM-1 node.
 *
 * All hardware-dependent values live here so the rest of the firmware
 * never hard-codes a GPIO number or a threshold.
 */
#pragma once

#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"

#define APP_VERSION "0.2.1"

/* ---------------------------------------------------------------------------
 * Analog inputs (ADC1 only: ADC2 is not usable while Wi-Fi is running)
 * ------------------------------------------------------------------------ */
#define PIN_PRESSURE_ADC_CH     ADC_CHANNEL_0   /* GPIO0 - potentiometer, simulated 4-20 mA transmitter */
#define PIN_LIGHT_ADC_CH        ADC_CHANNEL_1   /* GPIO1 - LDR voltage divider */
#define PIN_LEVEL_ADC_CH        ADC_CHANNEL_3   /* GPIO3 - water level sensor output */

/* ---------------------------------------------------------------------------
 * Digital I/O
 * ------------------------------------------------------------------------ */
#define PIN_LEVEL_POWER         GPIO_NUM_4      /* powers the water sensor only while measuring (limits electrolysis) */
#define PIN_GREEN_LED           GPIO_NUM_5      /* heartbeat: system alive */
#define PIN_DHT11               GPIO_NUM_6      /* DHT11 single-wire data line */
#define PIN_RED_LED             GPIO_NUM_7      /* alarm lamp: blinking = unacknowledged, steady = acknowledged */
#define PIN_ACK_BUTTON          GPIO_NUM_9      /* on-board BOOT button, active low: alarm acknowledgement */
#define PIN_BUZZER              GPIO_NUM_10     /* active buzzer through an NPN transistor */

/* ---------------------------------------------------------------------------
 * Timing
 * ------------------------------------------------------------------------ */
#define ACQ_PERIOD_MS           100     /* analog acquisition period (filter window = FILTER_LEN x period) */
#define DHT_PERIOD_MS           2000    /* DHT11 cannot be read faster than ~1 Hz */
#define DHT_MAX_CONSECUTIVE_ERR 3       /* consecutive read failures before declaring a sensor fault */
#define PROCESSING_TIMEOUT_MS   2000    /* no sample for this long = acquisition stalled */
#define ALARM_POLL_MS           50      /* alarm task cycle (button debounce, lamp blinking) */
#define HEALTH_PERIOD_MS        1000

/* ---------------------------------------------------------------------------
 * Signal conditioning
 * ------------------------------------------------------------------------ */
#define ADC_OVERSAMPLING        8       /* raw reads averaged per measurement */
/* Moving-average length: FILTER_LEN in processing_core.h */

/* 4-20 mA loop read across a virtual 100 ohm shunt: 4 mA = 400 mV, 20 mA = 2000 mV */
#define SHUNT_OHMS              100.0f
#define PRESSURE_RANGE_BAR      10.0f   /* 4 mA = 0 bar, 20 mA = 10 bar */

/* Water level sensor calibration: measure your own dry / fully immersed values */
#define LEVEL_EMPTY_MV          0
#define LEVEL_FULL_MV           1600

/* LDR divider calibration */
#define LIGHT_DARK_MV           100
#define LIGHT_BRIGHT_MV         2400

/* ---------------------------------------------------------------------------
 * Alarm set points
 * ------------------------------------------------------------------------ */
#define ALM_PRESSURE_HIGH_BAR   8.0f
#define ALM_PRESSURE_HYST_BAR   0.5f
#define ALM_LEVEL_LOW_PCT       20.0f
#define ALM_LEVEL_HYST_PCT      5.0f
#define ALM_TEMP_HIGH_C         30.0f   /* easy to trigger by holding the DHT11 between your fingers */
#define ALM_TEMP_HYST_C         1.0f

/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */

/*
 * USB Device on the High-Speed (USB-OTG 2.0, UTMI PHY) peripheral of ESP32-P4.
 *
 * TinyUSB is installed on TINYUSB_PORT_HIGH_SPEED_0 and exposes one CDC-ACM
 * interface that echoes back everything it receives.
 */

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_check.h"
#include "tinyusb.h"
#include "tinyusb_default_config.h"
#include "tinyusb_cdc_acm.h"
#include "sdkconfig.h"
#include "dual_port_example.h"

static const char *TAG = "hs_device";

typedef struct {
    uint8_t buf[CONFIG_TINYUSB_CDC_RX_BUFSIZE];
    size_t len;
    int itf;
} rx_msg_t;

static QueueHandle_t s_rx_queue;

static void cdc_rx_cb(int itf, cdcacm_event_t *event)
{
    rx_msg_t msg = { .itf = itf };
    if (tinyusb_cdcacm_read(itf, msg.buf, sizeof(msg.buf), &msg.len) == ESP_OK && msg.len) {
        xQueueSend(s_rx_queue, &msg, 0);
    }
}

static void cdc_line_state_cb(int itf, cdcacm_event_t *event)
{
    ESP_LOGI(TAG, "[HS device] CDC%d line state: DTR=%d RTS=%d", itf,
             event->line_state_changed_data.dtr, event->line_state_changed_data.rts);
}

static void tusb_event_cb(tinyusb_event_t *event, void *arg)
{
    switch (event->id) {
    case TINYUSB_EVENT_ATTACHED:
        ESP_LOGI(TAG, "[HS device] Attached to host");
        break;
    case TINYUSB_EVENT_DETACHED:
        ESP_LOGI(TAG, "[HS device] Detached from host");
        break;
    default:
        break;
    }
}

static void echo_task(void *arg)
{
    static rx_msg_t msg;
    while (1) {
        if (xQueueReceive(s_rx_queue, &msg, portMAX_DELAY)) {
            ESP_LOGI(TAG, "[HS device] CDC%d received %u bytes", msg.itf, (unsigned)msg.len);
            ESP_LOG_BUFFER_HEXDUMP(TAG, msg.buf, msg.len, ESP_LOG_DEBUG);
            tinyusb_cdcacm_write_queue(msg.itf, msg.buf, msg.len);
            esp_err_t err = tinyusb_cdcacm_write_flush(msg.itf, pdMS_TO_TICKS(100));
            if (err != ESP_OK) {
                ESP_LOGW(TAG, "CDC write flush: %s", esp_err_to_name(err));
            }
        }
    }
}

esp_err_t hs_device_start(void)
{
    s_rx_queue = xQueueCreate(4, sizeof(rx_msg_t));
    ESP_RETURN_ON_FALSE(s_rx_queue, ESP_ERR_NO_MEM, TAG, "queue create failed");

    // Explicitly select the High-Speed port (this is also the ESP32-P4 default)
    tinyusb_config_t tusb_cfg = TINYUSB_DEFAULT_CONFIG(tusb_event_cb);
    tusb_cfg.port = TINYUSB_PORT_HIGH_SPEED_0;
    ESP_RETURN_ON_ERROR(tinyusb_driver_install(&tusb_cfg), TAG, "tinyusb install failed");

    const tinyusb_config_cdcacm_t acm_cfg = {
        .cdc_port = TINYUSB_CDC_ACM_0,
        .callback_rx = cdc_rx_cb,
        .callback_line_state_changed = cdc_line_state_cb,
    };
    ESP_RETURN_ON_ERROR(tinyusb_cdcacm_init(&acm_cfg), TAG, "CDC-ACM init failed");

    BaseType_t ok = xTaskCreate(echo_task, "cdc_echo", 4096, NULL, 4, NULL);
    ESP_RETURN_ON_FALSE(ok == pdPASS, ESP_ERR_NO_MEM, TAG, "echo task create failed");

    ESP_LOGI(TAG, "TinyUSB CDC-ACM device started on HS port");
    return ESP_OK;
}

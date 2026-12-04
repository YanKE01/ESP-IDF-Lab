/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */

#include "esp_log.h"
#include "sdkconfig.h"
#include "dual_port_example.h"

#if !CONFIG_IDF_TARGET_ESP32P4
#error "This example requires ESP32-P4 (USB-OTG 1.1 FS + USB-OTG 2.0 HS)"
#endif

static const char *TAG = "example";

void app_main(void)
{
    ESP_LOGI(TAG, "ESP32-P4 dual USB: FS port = Host, HS port = Device");

    // USB-OTG 2.0 (HS, UTMI PHY): TinyUSB CDC-ACM device
    ESP_ERROR_CHECK(hs_device_start());

    // USB-OTG 1.1 (FS, FSLS PHY): USB Host Library
    ESP_ERROR_CHECK(fs_host_start());

    ESP_LOGI(TAG, "Both USB ports running");
}

/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */

/*
 * USB Host on the Full-Speed (USB-OTG 1.1) peripheral of ESP32-P4.
 *
 * - The USB Host Library is installed only on the FS peripheral by setting
 *   usb_host_config_t.peripheral_map. On ESP32-P4 peripheral 0 is the HS
 *   (USB-OTG 2.0) controller and peripheral 1 is the FS (USB-OTG 1.1)
 *   controller, see USB_DWC_LL_GET_HW() in esp_hal_usb.
 * - A minimal client prints the device/config/string descriptors of every
 *   device that gets connected to the FS port.
 */

#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_bit_defs.h"
#include "usb/usb_host.h"
#include "dual_port_example.h"

#define FS_HOST_PERIPHERAL_MAP      BIT1    // ESP32-P4: index 1 == USB-OTG 1.1 (Full-Speed)
#define HOST_LIB_TASK_PRIORITY      5
#define CLIENT_TASK_PRIORITY        4
#define CLIENT_MAX_DEVICES          8

static const char *TAG = "fs_host";

typedef struct {
    usb_host_client_handle_t client_hdl;
    // Filled from the client event callback, consumed in the client task.
    uint8_t new_dev_addr[CLIENT_MAX_DEVICES];
    usb_device_handle_t gone_dev_hdl[CLIENT_MAX_DEVICES];
    // Devices currently opened by this client.
    usb_device_handle_t opened[CLIENT_MAX_DEVICES];
} fs_client_t;

static void host_lib_task(void *arg)
{
    TaskHandle_t parent = (TaskHandle_t)arg;

    const usb_host_config_t host_config = {
        .skip_phy_setup = false,
        .intr_flags = ESP_INTR_FLAG_LOWMED,
        .peripheral_map = FS_HOST_PERIPHERAL_MAP,
    };
    esp_err_t ret = usb_host_install(&host_config);
    ESP_LOGI(TAG, "USB Host installed on FS port: %s", esp_err_to_name(ret));
    xTaskNotify(parent, (uint32_t)ret, eSetValueWithOverwrite);
    if (ret != ESP_OK) {
        vTaskDelete(NULL);
        return;
    }

    while (1) {
        uint32_t event_flags;
        usb_host_lib_handle_events(portMAX_DELAY, &event_flags);
        if (event_flags & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) {
            ESP_LOGD(TAG, "No more clients");
        }
        if (event_flags & USB_HOST_LIB_EVENT_FLAGS_ALL_FREE) {
            ESP_LOGI(TAG, "All devices freed");
        }
    }
}

static void client_event_cb(const usb_host_client_event_msg_t *event_msg, void *arg)
{
    // Runs inside usb_host_client_handle_events() in client_task context,
    // so no locking is needed. Only record the event here.
    fs_client_t *client = (fs_client_t *)arg;
    switch (event_msg->event) {
    case USB_HOST_CLIENT_EVENT_NEW_DEV:
        for (int i = 0; i < CLIENT_MAX_DEVICES; i++) {
            if (client->new_dev_addr[i] == 0) {
                client->new_dev_addr[i] = event_msg->new_dev.address;
                break;
            }
        }
        break;
    case USB_HOST_CLIENT_EVENT_DEV_GONE:
        for (int i = 0; i < CLIENT_MAX_DEVICES; i++) {
            if (client->gone_dev_hdl[i] == NULL) {
                client->gone_dev_hdl[i] = event_msg->dev_gone.dev_hdl;
                break;
            }
        }
        break;
    default:
        break;
    }
}

static void print_device(usb_device_handle_t dev_hdl)
{
    usb_device_info_t dev_info;
    const usb_device_desc_t *dev_desc;
    const usb_config_desc_t *config_desc;

    ESP_ERROR_CHECK(usb_host_device_info(dev_hdl, &dev_info));
    ESP_LOGI(TAG, "Device address %d, %s speed", dev_info.dev_addr,
    (const char *[]) {
        "Low", "Full", "High"
    }[dev_info.speed]);

    ESP_ERROR_CHECK(usb_host_get_device_descriptor(dev_hdl, &dev_desc));
    usb_print_device_descriptor(dev_desc);

    ESP_ERROR_CHECK(usb_host_get_active_config_descriptor(dev_hdl, &config_desc));
    usb_print_config_descriptor(config_desc, NULL);

    if (dev_info.str_desc_manufacturer) {
        usb_print_string_descriptor(dev_info.str_desc_manufacturer);
    }
    if (dev_info.str_desc_product) {
        usb_print_string_descriptor(dev_info.str_desc_product);
    }
    if (dev_info.str_desc_serial_num) {
        usb_print_string_descriptor(dev_info.str_desc_serial_num);
    }
}

static void handle_pending(fs_client_t *client)
{
    for (int i = 0; i < CLIENT_MAX_DEVICES; i++) {
        uint8_t addr = client->new_dev_addr[i];
        if (addr == 0) {
            continue;
        }
        client->new_dev_addr[i] = 0;

        usb_device_handle_t dev_hdl;
        if (usb_host_device_open(client->client_hdl, addr, &dev_hdl) != ESP_OK) {
            ESP_LOGE(TAG, "Failed to open device at address %d", addr);
            continue;
        }
        bool stored = false;
        for (int j = 0; j < CLIENT_MAX_DEVICES; j++) {
            if (client->opened[j] == NULL) {
                client->opened[j] = dev_hdl;
                stored = true;
                break;
            }
        }
        ESP_LOGI(TAG, "[FS host] New device connected");
        print_device(dev_hdl);
        if (!stored) {
            ESP_LOGW(TAG, "Too many devices, closing address %d", addr);
            usb_host_device_close(client->client_hdl, dev_hdl);
        }
    }

    for (int i = 0; i < CLIENT_MAX_DEVICES; i++) {
        usb_device_handle_t dev_hdl = client->gone_dev_hdl[i];
        if (dev_hdl == NULL) {
            continue;
        }
        client->gone_dev_hdl[i] = NULL;
        for (int j = 0; j < CLIENT_MAX_DEVICES; j++) {
            if (client->opened[j] == dev_hdl) {
                ESP_ERROR_CHECK(usb_host_device_close(client->client_hdl, dev_hdl));
                client->opened[j] = NULL;
                ESP_LOGI(TAG, "[FS host] Device disconnected");
                break;
            }
        }
    }
}

static void client_task(void *arg)
{
    static fs_client_t client = {0};

    const usb_host_client_config_t client_config = {
        .is_synchronous = false,
        .max_num_event_msg = 5,
        .async = {
            .client_event_callback = client_event_cb,
            .callback_arg = &client,
        },
    };
    ESP_ERROR_CHECK(usb_host_client_register(&client_config, &client.client_hdl));
    ESP_LOGI(TAG, "Client registered, waiting for devices on the FS port...");

    while (1) {
        usb_host_client_handle_events(client.client_hdl, portMAX_DELAY);
        handle_pending(&client);
    }
}

esp_err_t fs_host_start(void)
{
    BaseType_t ok = xTaskCreatePinnedToCore(host_lib_task, "usb_host_fs", 4096,
                                            xTaskGetCurrentTaskHandle(),
                                            HOST_LIB_TASK_PRIORITY, NULL, 0);
    ESP_RETURN_ON_FALSE(ok == pdPASS, ESP_ERR_NO_MEM, TAG, "host lib task create failed");

    // Wait until usb_host_install() has finished before registering a client
    uint32_t install_ret;
    xTaskNotifyWait(0, UINT32_MAX, &install_ret, portMAX_DELAY);
    ESP_RETURN_ON_ERROR((esp_err_t)install_ret, TAG, "usb_host_install failed");

    ok = xTaskCreatePinnedToCore(client_task, "usb_client_fs", 4096, NULL,
                                 CLIENT_TASK_PRIORITY, NULL, 0);
    ESP_RETURN_ON_FALSE(ok == pdPASS, ESP_ERR_NO_MEM, TAG, "client task create failed");
    return ESP_OK;
}

/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Install the USB Host Library on the Full-Speed USB-OTG peripheral
 *        and start a client that prints descriptors of every connected device.
 */
esp_err_t fs_host_start(void);

/**
 * @brief Install TinyUSB on the High-Speed USB-OTG peripheral and start a
 *        CDC-ACM echo device.
 */
esp_err_t hs_device_start(void);

#ifdef __cplusplus
}
#endif

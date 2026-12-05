/**
 * @file ble_service.h
 * @author jdanypa@gmail.com (Elemeants)
 * @brief NimBLE status service: advertising, GATT table, Just Works bonding, notify.
 *
 * Read-only view of the device_status snapshot. Never touches I2C, SD or the display.
 */
#pragma once

#include "esp_err.h"

/**
 * @brief Starts BLE (NVS, NimBLE host task, GATT table, advertising).
 *
 * Registers itself as the device_status change subscriber. Call after
 * device_status_init(). On failure the firmware keeps running without BLE.
 *
 * @return ESP_OK on success, ESP_FAIL if NVS or the NimBLE stack failed to start.
 */
esp_err_t ble_service_start(void);

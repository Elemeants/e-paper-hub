/**
 * @file ble_payload.h
 * @author jdanypa@gmail.com (Elemeants)
 * @brief Pure-C encoders for the BLE characteristic payloads (little-endian).
 *
 * No ESP-IDF, FreeRTOS or NimBLE dependency: host-testable. Every encoder returns
 * the number of bytes written, or 0 when an argument is NULL or `cap` is too small
 * for the fixed part. No dynamic allocation.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "status/device_status_types.h"

/** Battery Level: 1 B, clamped to 100. */
size_t ble_payload_encode_battery(const device_status_t* st, uint8_t* out,
                                  size_t cap);

/** Current Image: index u16, count u16, state u8, then the name (UTF-8, truncated). */
size_t ble_payload_encode_image(const device_status_t* st, uint8_t* out,
                                size_t cap);

/** Hardware Status: flags byte (1 = fault) + three raw status codes. */
size_t ble_payload_encode_hw(const device_status_t* st, uint8_t* out,
                             size_t cap);

/** Build Info: build_time_unix u32 + firmware version (max CFG_BLE_FW_VERSION_MAX B). */
size_t ble_payload_encode_build(uint32_t build_time_unix, const char* fw_version,
                                uint8_t* out, size_t cap);

/** Battery Voltage: battery_mv u16. */
size_t ble_payload_encode_voltage(const device_status_t* st, uint8_t* out,
                                  size_t cap);

/** MAX17048 VCELL raw (78.125 uV/LSB) to millivolts, 32-bit multiply. */
uint16_t ble_payload_vcell_raw_to_mv(uint16_t raw);

/**
 * @file ble_config.h
 * @brief All constants of the BLE status feature.
 *
 * ESP-free (no ESP-IDF, FreeRTOS or NimBLE includes), shared with the host tests.
 * Timing tunables can be overridden with -DCFG_BLE_*=... build flags; protocol
 * layout values (UUIDs, payload sizes, flag bits) are fixed. See
 * notes/ble-status-spec.md for the meaning of every value.
 */
#pragma once

#include <stdint.h>

#include "config/status_config.h"

/** Device Information strings */

#define CFG_BLE_DEVICE_NAME_PREFIX "InkPortrait-"
#define CFG_BLE_DEVICE_NAME_MAX 24
#define CFG_BLE_MANUFACTURER "InkPortrait"
#define CFG_BLE_MODEL_NUMBER "InkPortrait"
#define CFG_BLE_HW_REVISION "ESP32-DevKit/WS4.2-UC8176"

/** Standard 16-bit UUIDs */

#define CFG_BLE_UUID16_SVC_BATTERY 0x180F
#define CFG_BLE_UUID16_SVC_DEVICE_INFO 0x180A
#define CFG_BLE_UUID16_CHR_BATTERY_LEVEL 0x2A19
#define CFG_BLE_UUID16_CHR_MANUFACTURER 0x2A29
#define CFG_BLE_UUID16_CHR_MODEL_NUMBER 0x2A24
#define CFG_BLE_UUID16_CHR_HW_REVISION 0x2A27
#define CFG_BLE_UUID16_CHR_FW_REVISION 0x2A26
#define CFG_BLE_UUID16_CHR_SW_REVISION 0x2A28

/**
 * Custom service UUID 0eb01ca5-e032-48dc-9199-5073894d7ca4 as raw bytes in
 * NimBLE (little-endian) order. Byte 0 is the "last byte" of the string form:
 * the service uses CFG_BLE_UUID_BASE_ID, each characteristic replaces it with its ID.
 */
#define CFG_BLE_UUID_BASE_ID 0xA4
#define CFG_BLE_UUID_CHR_ID_IMAGE 0x01
#define CFG_BLE_UUID_CHR_ID_HW_STATUS 0x02
#define CFG_BLE_UUID_CHR_ID_BUILD_INFO 0x03
#define CFG_BLE_UUID_CHR_ID_BATT_VOLTAGE 0x04 /* phase 2, not registered yet */
#define CFG_BLE_UUID_BYTES(id)                                                 \
  (id), 0x7C, 0x4D, 0x89, 0x73, 0x50, 0x99, 0x91, 0xDC, 0x48, 0x32, 0xE0, \
      0xA5, 0x1C, 0xB0, 0x0E

/** Advertising */

#ifndef CFG_BLE_ADV_INTERVAL_MIN_MS
#define CFG_BLE_ADV_INTERVAL_MIN_MS 500
#endif
#ifndef CFG_BLE_ADV_INTERVAL_MAX_MS
#define CFG_BLE_ADV_INTERVAL_MAX_MS 1000
#endif
#define CFG_BLE_ADV_UNIT_US 625 /* HCI advertising interval unit: 0.625 ms */
#ifndef CFG_BLE_ADV_RETRY_MS
#define CFG_BLE_ADV_RETRY_MS 5000
#endif

/** Polling and notification timing */

#ifndef CFG_BLE_NOTIFY_MIN_INTERVAL_MS
#define CFG_BLE_NOTIFY_MIN_INTERVAL_MS 1000
#endif

/** Payload sizes */

#define CFG_BLE_IMAGE_NAME_MAX CFG_STATUS_IMAGE_NAME_MAX
#define CFG_BLE_FW_VERSION_MAX 48
#ifndef CFG_BLE_PREFERRED_MTU
#define CFG_BLE_PREFERRED_MTU 128
#endif
#define CFG_BLE_IMAGE_HEADER_LEN 5
#define CFG_BLE_HW_PAYLOAD_LEN 4
#define CFG_BLE_BUILD_HEADER_LEN 4
#define CFG_BLE_VOLTAGE_PAYLOAD_LEN 2
#define CFG_BLE_BATTERY_PAYLOAD_LEN 1
#define CFG_BLE_PAYLOAD_CACHE_MAX 80 /* >= largest payload (image: 5 + 64) */
#define CFG_BLE_BATTERY_PCT_MAX 100

_Static_assert(CFG_BLE_PAYLOAD_CACHE_MAX >= CFG_BLE_IMAGE_HEADER_LEN + CFG_BLE_IMAGE_NAME_MAX,
               "cache too small for the image payload");
_Static_assert(CFG_BLE_PAYLOAD_CACHE_MAX >= CFG_BLE_BUILD_HEADER_LEN + CFG_BLE_FW_VERSION_MAX,
               "cache too small for the build info payload");

/** Time and MAC-derived device name */

#define CFG_BLE_US_PER_MS 1000
#define CFG_BLE_MAC_LEN 6
#define CFG_BLE_MAC_NAME_HI_IDX 4
#define CFG_BLE_MAC_NAME_LO_IDX 5

/** VCELL register scaling: mV = raw * 5 / 64 (78.125 uV/LSB) */

#define CFG_BLE_VCELL_MUL 5
#define CFG_BLE_VCELL_DIV 64

/** Hardware Status flag bit positions (1 = fault) */

#define CFG_BLE_HW_FLAG_SCREEN_FAULT_BIT 0
#define CFG_BLE_HW_FLAG_SDCARD_FAULT_BIT 1
#define CFG_BLE_HW_FLAG_BATT_FAULT_BIT 2
#define CFG_BLE_HW_FLAG_RENDER_DISABLED_BIT 4

/** Security (values equal NimBLE's BLE_HS_IO_NO_INPUT_OUTPUT / key dist ENC|ID) */

#define CFG_BLE_SM_IO_CAP 0x03
#define CFG_BLE_SM_BONDING 1
#define CFG_BLE_SM_MITM 0
#define CFG_BLE_SM_SC 1
#define CFG_BLE_SM_KEY_DIST 0x03

/** Process-wide limits */

#define CFG_BLE_MAX_CONNECTIONS 1

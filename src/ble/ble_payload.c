/**
 * @file ble_payload.c
 * @author jdanypa@gmail.com (Elemeants)
 * @brief Pure-C encoders for the BLE characteristic payloads.
 */
#include "ble/ble_payload.h"

#include <string.h>

#include "config/ble_config.h"
#include "utils/utf8.h"

#define BITS_PER_BYTE 8

/** Private functions */

static void _put_u16(uint8_t* out, uint16_t v) {
  out[0] = (uint8_t)(v & 0xFF);
  out[1] = (uint8_t)(v >> BITS_PER_BYTE);
}

static void _put_u32(uint8_t* out, uint32_t v) {
  for (unsigned i = 0; i < sizeof(v); i++) {
    out[i] = (uint8_t)(v >> (BITS_PER_BYTE * i));
  }
}

size_t ble_payload_encode_battery(const device_status_t* st, uint8_t* out,
                                  size_t cap) {
  if (!st || !out || cap < CFG_BLE_BATTERY_PAYLOAD_LEN) return 0;
  out[0] = st->battery_pct > CFG_BLE_BATTERY_PCT_MAX ? CFG_BLE_BATTERY_PCT_MAX
                                                 : st->battery_pct;
  return CFG_BLE_BATTERY_PAYLOAD_LEN;
}

size_t ble_payload_encode_image(const device_status_t* st, uint8_t* out,
                                size_t cap) {
  if (!st || !out || cap < CFG_BLE_IMAGE_HEADER_LEN) return 0;
  _put_u16(out, st->image_index);
  _put_u16(out + 2, st->image_count);
  out[4] = st->render_state;

  size_t limit = cap - CFG_BLE_IMAGE_HEADER_LEN;
  if (limit > CFG_BLE_IMAGE_NAME_MAX) limit = CFG_BLE_IMAGE_NAME_MAX;
  const size_t name_len = utf8_prefix_len(
      st->image_name, strnlen(st->image_name, sizeof(st->image_name)), limit);
  memcpy(out + CFG_BLE_IMAGE_HEADER_LEN, st->image_name, name_len);
  return CFG_BLE_IMAGE_HEADER_LEN + name_len;
}

size_t ble_payload_encode_hw(const device_status_t* st, uint8_t* out,
                             size_t cap) {
  if (!st || !out || cap < CFG_BLE_HW_PAYLOAD_LEN) return 0;
  uint8_t flags = 0;
  if (st->screen_status) flags |= (uint8_t)(1U << CFG_BLE_HW_FLAG_SCREEN_FAULT_BIT);
  if (st->sdcard_status) flags |= (uint8_t)(1U << CFG_BLE_HW_FLAG_SDCARD_FAULT_BIT);
  if (st->batt_sensor_status) flags |= (uint8_t)(1U << CFG_BLE_HW_FLAG_BATT_FAULT_BIT);
  if (st->render_disabled) {
    flags |= (uint8_t)(1U << CFG_BLE_HW_FLAG_RENDER_DISABLED_BIT);
  }
  out[0] = flags;
  out[1] = st->screen_status;
  out[2] = st->sdcard_status;
  out[3] = st->batt_sensor_status;
  return CFG_BLE_HW_PAYLOAD_LEN;
}

size_t ble_payload_encode_build(uint32_t build_time_unix, const char* fw_version,
                                uint8_t* out, size_t cap) {
  if (!out || cap < CFG_BLE_BUILD_HEADER_LEN) return 0;
  _put_u32(out, build_time_unix);
  if (!fw_version) return CFG_BLE_BUILD_HEADER_LEN;

  size_t limit = cap - CFG_BLE_BUILD_HEADER_LEN;
  if (limit > CFG_BLE_FW_VERSION_MAX) limit = CFG_BLE_FW_VERSION_MAX;
  const size_t n =
      utf8_prefix_len(fw_version, strlen(fw_version), limit);
  memcpy(out + CFG_BLE_BUILD_HEADER_LEN, fw_version, n);
  return CFG_BLE_BUILD_HEADER_LEN + n;
}

size_t ble_payload_encode_voltage(const device_status_t* st, uint8_t* out,
                                  size_t cap) {
  if (!st || !out || cap < CFG_BLE_VOLTAGE_PAYLOAD_LEN) return 0;
  _put_u16(out, st->battery_mv);
  return CFG_BLE_VOLTAGE_PAYLOAD_LEN;
}

uint16_t ble_payload_vcell_raw_to_mv(uint16_t raw) {
  return (uint16_t)(((uint32_t)raw * CFG_BLE_VCELL_MUL) / CFG_BLE_VCELL_DIV);
}

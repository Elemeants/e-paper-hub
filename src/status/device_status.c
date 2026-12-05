/**
 * @file device_status.c
 * @author jdanypa@gmail.com (Elemeants)
 * @brief Mutex-guarded device status snapshot with a change callback.
 */
#include "status/device_status.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "utils/utf8.h"

/** Private variables */

static device_status_t snapshot;
static uint8_t last_notified_pct = 0;
static SemaphoreHandle_t lock = NULL;
static device_status_cb_t change_cb = NULL;
static void* change_ctx = NULL;

/** Private functions */

static bool _take(void) {
  return lock && xSemaphoreTake(lock, portMAX_DELAY) == pdTRUE;
}

static void _give(void) {
  xSemaphoreGive(lock);
}

/** Invokes the callback after the mutex was released. */
static void _notify(uint32_t mask) {
  if (!mask) return;
  device_status_cb_t cb;
  void* ctx;
  if (!_take()) return;
  cb = change_cb;
  ctx = change_ctx;
  _give();
  if (cb) cb(mask, ctx);
}

static uint8_t _abs_diff(uint8_t a, uint8_t b) {
  return a > b ? (uint8_t)(a - b) : (uint8_t)(b - a);
}

/** Public functions */

void device_status_init(void) {
  memset(&snapshot, 0, sizeof(snapshot));
  last_notified_pct = 0;
  if (!lock) {
    lock = xSemaphoreCreateMutex();
  }
}

void device_status_get(device_status_t* out) {
  if (!out) return;
  if (!_take()) {
    memset(out, 0, sizeof(*out));
    return;
  }
  *out = snapshot;
  _give();
}

void device_status_set_battery(uint8_t pct, uint16_t mv) {
  uint32_t mask = 0;
  if (!_take()) return;
  snapshot.battery_pct = pct;
  /* Compare with the last notified value so slow drift still notifies. */
  if (_abs_diff(pct, last_notified_pct) >= CFG_STATUS_BATT_NOTIFY_DELTA_PCT) {
    last_notified_pct = pct;
    mask |= DEVICE_STATUS_FIELD_BATTERY;
  }
  if (mv != snapshot.battery_mv) {
    snapshot.battery_mv = mv;
    mask |= DEVICE_STATUS_FIELD_VOLTAGE;
  }
  _give();
  _notify(mask);
}

void device_status_set_image(uint16_t index, uint16_t count, const char* name,
                             uint8_t state) {
  char buf[CFG_STATUS_IMAGE_NAME_MAX + 1];
  const char* src = name ? name : "";
  const size_t n = utf8_prefix_len(src, strlen(src), CFG_STATUS_IMAGE_NAME_MAX);
  memcpy(buf, src, n);
  buf[n] = '\0';

  uint32_t mask = 0;
  if (!_take()) return;
  if (index != snapshot.image_index || count != snapshot.image_count ||
      state != snapshot.render_state || strcmp(buf, snapshot.image_name) != 0) {
    snapshot.image_index = index;
    snapshot.image_count = count;
    snapshot.render_state = state;
    memcpy(snapshot.image_name, buf, n + 1);
    mask = DEVICE_STATUS_FIELD_IMAGE;
  }
  _give();
  _notify(mask);
}

void device_status_set_render_state(uint8_t state) {
  uint32_t mask = 0;
  if (!_take()) return;
  if (state != snapshot.render_state) {
    snapshot.render_state = state;
    mask = DEVICE_STATUS_FIELD_IMAGE;
  }
  _give();
  _notify(mask);
}

void device_status_set_hw(uint8_t screen, uint8_t sdcard, uint8_t batt,
                          bool render_disabled) {
  uint32_t mask = 0;
  if (!_take()) return;
  if (screen != snapshot.screen_status || sdcard != snapshot.sdcard_status ||
      batt != snapshot.batt_sensor_status ||
      render_disabled != snapshot.render_disabled) {
    snapshot.screen_status = screen;
    snapshot.sdcard_status = sdcard;
    snapshot.batt_sensor_status = batt;
    snapshot.render_disabled = render_disabled;
    mask = DEVICE_STATUS_FIELD_HW;
  }
  _give();
  _notify(mask);
}

void device_status_set_batt_status(uint8_t code) {
  uint32_t mask = 0;
  if (!_take()) return;
  if (code != snapshot.batt_sensor_status) {
    snapshot.batt_sensor_status = code;
    mask = DEVICE_STATUS_FIELD_HW;
  }
  _give();
  _notify(mask);
}

void device_status_register_cb(device_status_cb_t cb, void* ctx) {
  if (!_take()) return;
  change_cb = cb;
  change_ctx = ctx;
  _give();
}

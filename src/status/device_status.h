/**
 * @file device_status.h
 * @author jdanypa@gmail.com (Elemeants)
 * @brief Mutex-guarded device status snapshot with a change callback.
 *
 * Setters compare and invoke the callback (after releasing the mutex) only when
 * a value actually changed. The callback must be non-blocking.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "status/device_status_types.h"

/** Bit mask passed to the change callback. */
#define DEVICE_STATUS_FIELD_BATTERY (1U << 0)
#define DEVICE_STATUS_FIELD_VOLTAGE (1U << 1)
#define DEVICE_STATUS_FIELD_IMAGE (1U << 2)
#define DEVICE_STATUS_FIELD_HW (1U << 3)

typedef void (*device_status_cb_t)(uint32_t field_mask, void* ctx);

/** Creates the mutex and zeroes the snapshot. Call once before any other function. */
void device_status_init(void);

/** Copies the snapshot under the lock. */
void device_status_get(device_status_t* out);

/** Sets battery percent and millivolts (0 = unknown). Notifies on >= CFG_STATUS_BATT_NOTIFY_DELTA_PCT change. */
void device_status_set_battery(uint8_t pct, uint16_t mv);

/**
 * Sets image index, count, name and render state atomically (one lock, one callback).
 * The name is truncated on a UTF-8 boundary.
 */
void device_status_set_image(uint16_t index, uint16_t count, const char* name,
                             uint8_t state);

/** Updates only the render state. */
void device_status_set_render_state(uint8_t state);

void device_status_set_hw(uint8_t screen, uint8_t sdcard, uint8_t batt,
                          bool render_disabled);

/** Updates only batt_sensor_status (battery poll success/failure at runtime). */
void device_status_set_batt_status(uint8_t code);

/** Registers the single subscriber, replacing any previous one. */
void device_status_register_cb(device_status_cb_t cb, void* ctx);

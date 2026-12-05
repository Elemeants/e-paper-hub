/**
 * @file device_status_types.h
 * @author jdanypa@gmail.com (Elemeants)
 * @brief Device status snapshot type (pure C, no ESP/FreeRTOS includes).
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "config/status_config.h"

/** Image render states published in the snapshot. */
typedef enum {
  DEVICE_RENDER_IDLE = 0,
  DEVICE_RENDER_RENDERING = 1,
  DEVICE_RENDER_FAILED = 2,
} device_render_state_e;

/** Snapshot of the device state shared between the main task and BLE. */
typedef struct {
  uint8_t battery_pct;   /* 0-100 */
  uint16_t battery_mv;   /* 0 = unknown (phase 2) */
  uint16_t image_index;  /* 1-based, 0 = none */
  uint16_t image_count;
  char image_name[CFG_STATUS_IMAGE_NAME_MAX + 1];
  uint8_t render_state;  /* device_render_state_e */
  uint8_t screen_status, sdcard_status, batt_sensor_status; /* 0 = OK */
  bool render_disabled;
} device_status_t;

/**
 * @file config.h
 * @brief Umbrella for all build-time configuration (hub/main only).
 *
 * New constants go in the matching src/config/<feature>_config.h. board_pins.h is ESP-only and is
 * NOT included here so host-tested modules can include this file.
 */
#pragma once

#include "config/app_config.h"
#include "config/battery_config.h"
#include "config/ble_config.h"
#include "config/display_config.h"
#include "config/render_config.h"
#include "config/status_config.h"
#include "config/storage_config.h"

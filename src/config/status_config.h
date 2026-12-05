/**
 * @file status_config.h
 * @brief Device status layer settings (independent of BLE).
 *
 * ESP-free. Tunables can be overridden with -DCFG_STATUS_*=... build flags.
 */
#pragma once

/** Longest image file name kept in the status snapshot (UTF-8 bytes, truncated on a code point). */
#ifndef CFG_STATUS_IMAGE_NAME_MAX
#define CFG_STATUS_IMAGE_NAME_MAX 64
#endif

/** Minimum battery percent change since the last notification that notifies again. */
#ifndef CFG_STATUS_BATT_NOTIFY_DELTA_PCT
#define CFG_STATUS_BATT_NOTIFY_DELTA_PCT 1
#endif

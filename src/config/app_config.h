/**
 * @file app_config.h
 * @brief Application-level settings.
 *
 * ESP-free. Override with e.g. `build_flags = -DCFG_APP_IMAGE_PERIOD_MS=30000`.
 */
#pragma once

/** Delay between two image renders, in ms (a full B/W/R refresh takes about 15 s of it). */
#ifndef CFG_APP_IMAGE_PERIOD_MS
#define CFG_APP_IMAGE_PERIOD_MS 10000
#endif

/** Main loop sleep slice, in ms (battery poll granularity while waiting). */
#ifndef CFG_APP_MAIN_SLICE_MS
#define CFG_APP_MAIN_SLICE_MS 1000
#endif

/** Period of the background battery poll, in ms. */
#ifndef CFG_APP_BATT_POLL_PERIOD_MS
#define CFG_APP_BATT_POLL_PERIOD_MS 60000
#endif

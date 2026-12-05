/**
 * @file battery_config.h
 * @brief MAX17048 fuel gauge I2C settings (the 0x36 chip address is private to the driver).
 *
 * ESP-free. Tunables can be overridden with -DCFG_BATTERY_*=... build flags.
 */
#pragma once

/** I2C controller number (0 = I2C_NUM_0). */
#ifndef CFG_BATTERY_I2C_PORT
#define CFG_BATTERY_I2C_PORT 0
#endif

/** I2C bus clock in Hz. */
#ifndef CFG_BATTERY_I2C_FREQ_HZ
#define CFG_BATTERY_I2C_FREQ_HZ 100000
#endif

/** Enable the ESP32 internal pull-ups on SDA/SCL (board has no external ones). */
#ifndef CFG_BATTERY_I2C_INTERNAL_PULLUP
#define CFG_BATTERY_I2C_INTERNAL_PULLUP 1
#endif

/** Timeout of the presence probe at init, in ms. */
#ifndef CFG_BATTERY_PROBE_TIMEOUT_MS
#define CFG_BATTERY_PROBE_TIMEOUT_MS 2000
#endif

/** Timeout of a register read, in ms. */
#ifndef CFG_BATTERY_XFER_TIMEOUT_MS
#define CFG_BATTERY_XFER_TIMEOUT_MS 1000
#endif

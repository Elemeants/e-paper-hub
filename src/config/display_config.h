/**
 * @file display_config.h
 * @brief Panel geometry, pixel polarity and SPI limits of the 4.2" e-paper display.
 *
 * ESP-free. Tunables can be overridden at build time, e.g.
 * `build_flags = -DCFG_DISPLAY_W=296 -DCFG_DISPLAY_H=128` in platformio.ini.
 */
#pragma once

/** Panel size in pixels (Waveshare 4.2" B/W/R, UC8176). */
#ifndef CFG_DISPLAY_W
#define CFG_DISPLAY_W 400
#endif
#ifndef CFG_DISPLAY_H
#define CFG_DISPLAY_H 300
#endif

/** Byte value of a fully white B/W plane pixel run. */
#ifndef CFG_DISPLAY_BW_WHITE_BYTE
#define CFG_DISPLAY_BW_WHITE_BYTE 0xFF
#endif
/**
 * Single polarity switch for the red plane (0xFF = no red on Waveshare epd4in2b V1;
 * verify on hardware, see notes).
 */
#ifndef CFG_DISPLAY_RED_NONE_BYTE
#define CFG_DISPLAY_RED_NONE_BYTE 0xFF
#endif

/** Largest single SPI transfer (bus max_transfer_sz and send_data_buffer limit). */
#ifndef CFG_DISPLAY_SPI_MAX_TRANSFER_BYTES
#define CFG_DISPLAY_SPI_MAX_TRANSFER_BYTES 1000
#endif

/** SPI clock to the panel in Hz (the driver uses SPI_MASTER_FREQ_26M, i.e. 26.67 MHz, by default). */
#ifndef CFG_DISPLAY_SPI_FREQ_HZ
#define CFG_DISPLAY_SPI_FREQ_HZ 26666666
#endif

/** Timeout of regular BUSY waits (power on/off), in ms. */
#ifndef CFG_DISPLAY_BUSY_TIMEOUT_MS
#define CFG_DISPLAY_BUSY_TIMEOUT_MS 2000
#endif

/** Timeout of the refresh BUSY wait, in ms (a full B/W/R refresh takes about 15 s). */
#ifndef CFG_DISPLAY_REFRESH_TIMEOUT_MS
#define CFG_DISPLAY_REFRESH_TIMEOUT_MS 30000
#endif

/** Derived values (not overridable). */
#define CFG_DISPLAY_ROW_BYTES (CFG_DISPLAY_W / 8)
#define CFG_DISPLAY_PLANE_BYTES (CFG_DISPLAY_ROW_BYTES * CFG_DISPLAY_H)

_Static_assert(CFG_DISPLAY_W % 8 == 0, "width must be byte aligned");
_Static_assert(CFG_DISPLAY_RED_NONE_BYTE == 0x00 || CFG_DISPLAY_RED_NONE_BYTE == 0xFF,
               "frame.c derives the red bit with &1");
_Static_assert(CFG_DISPLAY_BW_WHITE_BYTE == 0x00 || CFG_DISPLAY_BW_WHITE_BYTE == 0xFF,
               "frame.c derives the white bit with &1");

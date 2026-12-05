/**
 * @file epd_stream.h
 * @brief Pure-C chunked streaming of 1bpp planes to an e-paper panel.
 *
 * No ESP-IDF headers: this module is unit-tested on the host (test/host).
 */
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define EPD_W 400
#define EPD_H 300
#define EPD_ROW_BYTES 50
#define EPD_PLANE_BYTES 15000
#define EPD_CHUNK_BYTES 1000 /* 20 rows */

#define EPD_BW_WHITE 0xFF
/* Single polarity switch for the red plane (0xFF = no red on Waveshare
 * epd4in2b V1; verify on hardware, see notes). */
#define EPD_RED_NONE 0xFF

/** Reads up to n bytes into dst; returns bytes read (0 on EOF), or a negative
 * value on a read error (aborts the stream). */
typedef ssize_t (*epd_read_fn)(void* ctx, uint8_t* dst, size_t n);
/** Consumes n bytes; returns 0 on success, non-zero on error. */
typedef int (*epd_sink_fn)(void* ctx, const uint8_t* buf, size_t n);

/**
 * Streams exactly EPD_PLANE_BYTES: y_offset rows of 0xFF, then
 * (EPD_H - y_offset) rows read from rd (short reads padded with 0xFF).
 * chunk_sz is rounded down to a multiple of EPD_ROW_BYTES (a chunk smaller than one row is an error).
 * Returns 0 on success, non-zero on error, read error or sink failure
 * (no further sink calls are made after a read error).
 */
int epd_stream_bw_plane(uint8_t* chunk, size_t chunk_sz, unsigned y_offset,
                        epd_read_fn rd, void* rctx, epd_sink_fn sink,
                        void* sctx);

/** Sends `total` bytes of `value` in chunks. Returns 0 on success. */
int epd_stream_fill(uint8_t* chunk, size_t chunk_sz, size_t total,
                    uint8_t value, epd_sink_fn sink, void* sctx);

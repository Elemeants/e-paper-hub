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

#include "config/render_config.h"

/* Aliases kept for one release; new code uses the CFG_* names. */
#define EPD_W CFG_DISPLAY_W
#define EPD_H CFG_DISPLAY_H
#define EPD_ROW_BYTES CFG_DISPLAY_ROW_BYTES
#define EPD_PLANE_BYTES CFG_DISPLAY_PLANE_BYTES
#define EPD_CHUNK_BYTES CFG_RENDER_CHUNK_BYTES
#define EPD_BW_WHITE CFG_DISPLAY_BW_WHITE_BYTE
#define EPD_RED_NONE CFG_DISPLAY_RED_NONE_BYTE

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

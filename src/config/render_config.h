/**
 * @file render_config.h
 * @brief Streaming/render layout: DMA chunk size, band rows and image placement.
 *
 * ESP-free. Tunables can be overridden with -DCFG_RENDER_*=... build flags.
 */
#pragma once

#include "config/display_config.h"

/** Bytes per streamed chunk / DMA buffer; must be a whole number of rows (20 rows by default). */
#ifndef CFG_RENDER_CHUNK_BYTES
#define CFG_RENDER_CHUNK_BYTES 1000
#endif

/** Rows of white padding above an SD image (the image is shifted down by this much). */
#ifndef CFG_RENDER_IMAGE_Y_OFFSET
#define CFG_RENDER_IMAGE_Y_OFFSET 21
#endif

/** Derived values (not overridable). */
#define CFG_RENDER_BAND_ROWS (CFG_RENDER_CHUNK_BYTES / CFG_DISPLAY_ROW_BYTES)
/** Bytes read from an SD image file; the last CFG_RENDER_IMAGE_Y_OFFSET rows are clipped. */
#define CFG_RENDER_IMAGE_READ_BYTES \
  (CFG_DISPLAY_PLANE_BYTES - CFG_RENDER_IMAGE_Y_OFFSET * CFG_DISPLAY_ROW_BYTES)

_Static_assert(CFG_RENDER_IMAGE_Y_OFFSET < CFG_DISPLAY_H, "image offset must be inside the panel");
_Static_assert(CFG_RENDER_CHUNK_BYTES >= CFG_DISPLAY_ROW_BYTES, "chunk >= one row");
_Static_assert(CFG_RENDER_CHUNK_BYTES % CFG_DISPLAY_ROW_BYTES == 0, "chunk must be whole rows");
_Static_assert(CFG_DISPLAY_PLANE_BYTES % CFG_RENDER_CHUNK_BYTES == 0,
               "chunk divides plane (renderer band loop)");
/* Redundant while CFG_RENDER_BAND_ROWS is derived from the chunk size (implied by the plane assert);
 * kept so it still fires if BAND_ROWS ever becomes independently overridable. */
_Static_assert(CFG_DISPLAY_H % CFG_RENDER_BAND_ROWS == 0,
               "bands tile the panel (renderer loop overruns otherwise)");
_Static_assert(CFG_RENDER_CHUNK_BYTES <= CFG_DISPLAY_SPI_MAX_TRANSFER_BYTES,
               "chunk <= SPI max transfer");

/**
 * @file epd_stream.c
 * @brief See epd_stream.h.
 */
#include "epd/epd_stream.h"

#include <string.h>

static size_t _round_chunk(size_t chunk_sz) {
  return chunk_sz - chunk_sz % CFG_DISPLAY_ROW_BYTES;
}

int epd_stream_fill(uint8_t* chunk, size_t chunk_sz, size_t total,
                    uint8_t value, epd_sink_fn sink, void* sctx) {
  if (chunk_sz == 0) return -1;
  size_t n = total < chunk_sz ? total : chunk_sz;
  memset(chunk, value, n);
  while (total > 0) {
    n = total < chunk_sz ? total : chunk_sz;
    if (sink(sctx, chunk, n) != 0) return -1;
    total -= n;
  }
  return 0;
}

int epd_stream_bw_plane(uint8_t* chunk, size_t chunk_sz, unsigned y_offset,
                        epd_read_fn rd, void* rctx, epd_sink_fn sink,
                        void* sctx) {
  chunk_sz = _round_chunk(chunk_sz);
  if (chunk_sz == 0) return -1;
  if (y_offset > CFG_DISPLAY_H) y_offset = CFG_DISPLAY_H;

  size_t pad = (size_t)y_offset * CFG_DISPLAY_ROW_BYTES;
  if (epd_stream_fill(chunk, chunk_sz, pad, CFG_DISPLAY_BW_WHITE_BYTE, sink, sctx) != 0)
    return -1;

  size_t remaining = CFG_DISPLAY_PLANE_BYTES - pad;
  int eof = 0;
  while (remaining > 0) {
    size_t n = remaining < chunk_sz ? remaining : chunk_sz;
    ssize_t r = eof ? 0 : rd(rctx, chunk, n);
    if (r < 0) return -1;
    size_t got = (size_t)r;
    if (got > n) got = n;
    if (got < n) {
      eof = 1;
      memset(chunk + got, CFG_DISPLAY_BW_WHITE_BYTE, n - got);
    }
    if (sink(sctx, chunk, n) != 0) return -1;
    remaining -= n;
  }
  return 0;
}

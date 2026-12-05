#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config/render_config.h"
#include "epd/epd_stream.h"

static int failures;
#define CHECK(c)                                              \
  do {                                                        \
    if (!(c)) {                                               \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);     \
      failures++;                                             \
    }                                                         \
  } while (0)

typedef struct {
  uint8_t data[CFG_DISPLAY_PLANE_BYTES + 100];
  size_t len;
  size_t max_chunk;
  int calls;
  int fail_after; /* fail on this call index, -1 never */
} sink_t;

static int sink_fn(void* c, const uint8_t* b, size_t n) {
  sink_t* s = c;
  if (s->fail_after >= 0 && s->calls == s->fail_after) return -1;
  s->calls++;
  if (n > s->max_chunk) s->max_chunk = n;
  if (s->len + n > sizeof(s->data)) return -1;
  memcpy(s->data + s->len, b, n);
  s->len += n;
  return 0;
}

typedef struct {
  const uint8_t* data;
  size_t len, pos;
} src_t;

static ssize_t read_fn(void* c, uint8_t* dst, size_t n) {
  src_t* s = c;
  size_t k = s->len - s->pos;
  if (k > n) k = n;
  memcpy(dst, s->data + s->pos, k);
  s->pos += k;
  return k;
}

/* Fails with -1 once `fail_at` bytes have been served. */
typedef struct {
  src_t src;
  size_t fail_at;
} errsrc_t;

static ssize_t err_read_fn(void* c, uint8_t* dst, size_t n) {
  errsrc_t* e = c;
  if (e->src.pos >= e->fail_at) return -1;
  return read_fn(&e->src, dst, n);
}

static uint8_t file[CFG_DISPLAY_PLANE_BYTES];

static void run(size_t file_len, unsigned off, size_t chunk_sz) {
  static sink_t sk;
  uint8_t* chunk = malloc(chunk_sz);
  src_t src = {file, file_len, 0};
  memset(&sk, 0, sizeof(sk));
  sk.fail_after = -1;
  int r = epd_stream_bw_plane(chunk, chunk_sz, off, read_fn, &src, sink_fn, &sk);
  if (chunk_sz < CFG_DISPLAY_ROW_BYTES) {
    CHECK(r != 0);
    CHECK(sk.len == 0);
    free(chunk);
    return;
  }
  CHECK(r == 0);
  CHECK(sk.len == CFG_DISPLAY_PLANE_BYTES);
  size_t eff = chunk_sz - chunk_sz % CFG_DISPLAY_ROW_BYTES;
  CHECK(sk.max_chunk <= eff);
  size_t pad = (size_t)(off > CFG_DISPLAY_H ? CFG_DISPLAY_H : off) * CFG_DISPLAY_ROW_BYTES;
  for (size_t i = 0; i < pad; i++) CHECK(sk.data[i] == 0xFF);
  size_t avail = CFG_DISPLAY_PLANE_BYTES - pad;
  size_t from_file = file_len < avail ? file_len : avail;
  CHECK(memcmp(sk.data + pad, file, from_file) == 0);
  for (size_t i = pad + from_file; i < CFG_DISPLAY_PLANE_BYTES; i++)
    CHECK(sk.data[i] == 0xFF);
  CHECK(src.pos == (file_len < CFG_DISPLAY_PLANE_BYTES - pad ? file_len : CFG_DISPLAY_PLANE_BYTES - pad));
  free(chunk);
}

int main(void) {
  for (size_t i = 0; i < sizeof(file); i++) file[i] = (uint8_t)(i * 7 + 3);
  /* make sure file bytes are not accidentally 0xFF padding */
  const unsigned offs[] = {0, 21, CFG_DISPLAY_H};
  const size_t chunks[] = {CFG_DISPLAY_ROW_BYTES, CFG_RENDER_CHUNK_BYTES - 1, CFG_RENDER_CHUNK_BYTES, CFG_DISPLAY_PLANE_BYTES, CFG_DISPLAY_ROW_BYTES / 5, CFG_DISPLAY_ROW_BYTES - 1};
  const size_t lens[] = {CFG_DISPLAY_PLANE_BYTES, CFG_DISPLAY_PLANE_BYTES - 1000, 100, 0, 1};
  for (size_t o = 0; o < sizeof(offs) / sizeof(offs[0]); o++)
    for (size_t c = 0; c < sizeof(chunks) / sizeof(chunks[0]); c++)
      for (size_t l = 0; l < sizeof(lens) / sizeof(lens[0]); l++)
        run(lens[l], offs[o], chunks[c]);

  /* fill */
  {
    static sink_t sk;
    uint8_t chunk[CFG_RENDER_CHUNK_BYTES];
    memset(&sk, 0, sizeof(sk));
    sk.fail_after = -1;
    CHECK(epd_stream_fill(chunk, sizeof(chunk), CFG_DISPLAY_PLANE_BYTES, CFG_DISPLAY_RED_NONE_BYTE,
                          sink_fn, &sk) == 0);
    CHECK(sk.len == CFG_DISPLAY_PLANE_BYTES);
    for (size_t i = 0; i < sk.len; i++) CHECK(sk.data[i] == CFG_DISPLAY_RED_NONE_BYTE);
    CHECK(sk.max_chunk == CFG_RENDER_CHUNK_BYTES);

    memset(&sk, 0, sizeof(sk));
    sk.fail_after = 2;
    CHECK(epd_stream_fill(chunk, sizeof(chunk), CFG_DISPLAY_PLANE_BYTES, 0x5A, sink_fn,
                          &sk) != 0);
    memset(&sk, 0, sizeof(sk));
    sk.fail_after = -1;
    CHECK(epd_stream_fill(chunk, sizeof(chunk), 1234, 0x5A, sink_fn, &sk) == 0);
    CHECK(sk.len == 1234 && sk.data[1233] == 0x5A);
  }
  /* bw_plane sink failures: padding phase and file phase */
  {
    static sink_t sk;
    uint8_t chunk[CFG_RENDER_CHUNK_BYTES];
    const int fails[] = {0, 3};
    for (int i = 0; i < 2; i++) {
      src_t src = {file, sizeof(file), 0};
      memset(&sk, 0, sizeof(sk));
      sk.fail_after = fails[i];
      CHECK(epd_stream_bw_plane(chunk, sizeof(chunk), 21, read_fn, &src, sink_fn,
                                &sk) != 0);
    }
    /* fill failing on call 2 stops there */
    memset(&sk, 0, sizeof(sk));
    sk.fail_after = 2;
    CHECK(epd_stream_fill(chunk, sizeof(chunk), CFG_DISPLAY_PLANE_BYTES, 0, sink_fn, &sk) != 0);
    CHECK(sk.calls == 2);
  }
  /* read error mid-file aborts: nonzero, no sink calls after the error */
  {
    static sink_t sk;
    uint8_t chunk[CFG_RENDER_CHUNK_BYTES];
    errsrc_t e = {{file, sizeof(file), 0}, 3 * CFG_RENDER_CHUNK_BYTES};
    memset(&sk, 0, sizeof(sk));
    sk.fail_after = -1;
    CHECK(epd_stream_bw_plane(chunk, sizeof(chunk), 21, err_read_fn, &e,
                              sink_fn, &sk) != 0);
    /* 21 rows pad = 1050 B -> 2 sink calls, then 3 good chunks, error on 4th read */
    CHECK(sk.len < CFG_DISPLAY_PLANE_BYTES);
    size_t calls = sk.calls;
#if CFG_RENDER_CHUNK_BYTES == 1000 && CFG_DISPLAY_W == 400
    CHECK(calls == 2 + 3);
#else
    CHECK(calls > 0); /* exact count depends on geometry */
#endif
  }
  if (failures) {
    printf("%d failure(s)\n", failures);
    return 1;
  }
  printf("test_epd_stream: OK\n");
  return 0;
}

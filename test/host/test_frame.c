#include <stdio.h>
#include <string.h>

#include "config/render_config.h"
#include "screen/frame.h"

#define B CFG_RENDER_BAND_ROWS /* band rows */
#define ORG (2 * B)            /* y origin of the test band */

static int failures;
#define CHECK(c)                                          \
  do {                                                    \
    if (!(c)) {                                           \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
      failures++;                                         \
    }                                                     \
  } while (0)

#define RED_BIT_PRESENT (CFG_DISPLAY_RED_NONE_BYTE == 0xFF ? 0 : 1)

static int bit(const uint8_t* p, int row, int x) {
  return (p[row * CFG_DISPLAY_ROW_BYTES + x / 8] >> (7 - x % 8)) & 1;
}

int main(void) {
  uint8_t bw[CFG_RENDER_CHUNK_BYTES], red[CFG_RENDER_CHUNK_BYTES];
  graphics_frame_buffer_t fb = {bw, red, CFG_DISPLAY_W, B, ORG};

  /* clear */
  graphics_frame_buffer_clear(&fb, GRAPHICS_COLOR_WHITE);
  for (int i = 0; i < CFG_RENDER_CHUNK_BYTES; i++) {
    CHECK(bw[i] == 0xFF);
    CHECK(red[i] == CFG_DISPLAY_RED_NONE_BYTE);
  }
  graphics_frame_buffer_clear(&fb, GRAPHICS_COLOR_BLACK);
  for (int i = 0; i < CFG_RENDER_CHUNK_BYTES; i++) CHECK(bw[i] == 0x00);

  /* MSB-first packing */
  graphics_frame_buffer_clear(&fb, GRAPHICS_COLOR_WHITE);
  graphics_frame_buffer_draw_pixel(&fb, 0, ORG, GRAPHICS_COLOR_BLACK);
  CHECK(bw[0] == 0x7F);
  graphics_frame_buffer_draw_pixel(&fb, 7, ORG, GRAPHICS_COLOR_BLACK);
  CHECK(bw[0] == 0x7E);
  graphics_frame_buffer_draw_pixel(&fb, 9, ORG + 1, GRAPHICS_COLOR_BLACK);
  CHECK(bw[CFG_DISPLAY_ROW_BYTES + 1] == 0xBF);
  graphics_frame_buffer_draw_pixel(&fb, CFG_DISPLAY_W - 1, ORG + B - 1, GRAPHICS_COLOR_BLACK);
  CHECK(bw[(B - 1) * CFG_DISPLAY_ROW_BYTES + CFG_DISPLAY_ROW_BYTES - 1] == 0xFE);
  CHECK(red[0] == CFG_DISPLAY_RED_NONE_BYTE);

  /* back to white restores the bit */
  graphics_frame_buffer_draw_pixel(&fb, 0, ORG, GRAPHICS_COLOR_WHITE);
  CHECK(bw[0] == 0xFE);

  /* clipping: outside band or width must not touch memory */
  graphics_frame_buffer_clear(&fb, GRAPHICS_COLOR_WHITE);
  graphics_frame_buffer_draw_pixel(&fb, 0, ORG - 1, GRAPHICS_COLOR_BLACK);
  graphics_frame_buffer_draw_pixel(&fb, 0, ORG + B, GRAPHICS_COLOR_BLACK);
  graphics_frame_buffer_draw_pixel(&fb, CFG_DISPLAY_W, ORG + 10, GRAPHICS_COLOR_BLACK);
  graphics_frame_buffer_draw_pixel(&fb, 0, 0, GRAPHICS_COLOR_BLACK);
  for (int i = 0; i < CFG_RENDER_CHUNK_BYTES; i++) CHECK(bw[i] == 0xFF);

  /* red: bw stays white, red bit flips to "present" */
  graphics_frame_buffer_draw_pixel(&fb, 3, ORG + 1, GRAPHICS_COLOR_RED);
  CHECK(bit(bw, 1, 3) == 1);
  CHECK(bit(red, 1, 3) == RED_BIT_PRESENT);
  CHECK(bit(red, 1, 4) == !RED_BIT_PRESENT);

  /* single-plane frames: NULL plane is skipped */
  graphics_frame_buffer_t only_bw = {bw, NULL, CFG_DISPLAY_W, B, 0};
  graphics_frame_buffer_clear(&only_bw, GRAPHICS_COLOR_WHITE);
  graphics_frame_buffer_fill_rectangle(&only_bw, 8, 2, 8, 2, GRAPHICS_COLOR_BLACK);
  CHECK(bw[2 * CFG_DISPLAY_ROW_BYTES + 1] == 0x00);
  CHECK(bw[3 * CFG_DISPLAY_ROW_BYTES + 1] == 0x00);
  CHECK(bw[4 * CFG_DISPLAY_ROW_BYTES + 1] == 0xFF);

  /* fill_rectangle spanning bands only paints the band's rows */
  graphics_frame_buffer_t band2 = {bw, NULL, CFG_DISPLAY_W, B, B};
  graphics_frame_buffer_clear(&band2, GRAPHICS_COLOR_WHITE);
  graphics_frame_buffer_fill_rectangle(&band2, 0, B - 5, 8, 10, GRAPHICS_COLOR_BLACK);
  for (int r = 0; r < 5; r++) CHECK(bw[r * CFG_DISPLAY_ROW_BYTES] == 0x00);
  CHECK(bw[5 * CFG_DISPLAY_ROW_BYTES] == 0xFF);

  /* text draws inside the band */
  graphics_frame_buffer_t tb = {bw, NULL, CFG_DISPLAY_W, B, 0};
  graphics_frame_buffer_clear(&tb, GRAPHICS_COLOR_WHITE);
  graphics_frame_buffer_draw_text(&tb, 0, 0, "A", GRAPHICS_COLOR_BLACK);
  int black = 0;
  for (int i = 0; i < CFG_RENDER_CHUNK_BYTES; i++) black += bw[i] != 0xFF;
  CHECK(black > 0);

  /* draw_line / draw_rectangle (must terminate) */
  {
    graphics_frame_buffer_t lb = {bw, NULL, CFG_DISPLAY_W, B, 0};
    graphics_frame_buffer_clear(&lb, GRAPHICS_COLOR_WHITE);
    graphics_frame_buffer_draw_line(&lb, 2, 5, 12, 5, GRAPHICS_COLOR_BLACK);
    for (int x = 0; x < 20; x++) CHECK(bit(bw, 5, x) == !(x >= 2 && x <= 12));
    CHECK(bit(bw, 4, 5) == 1 && bit(bw, 6, 5) == 1);

    graphics_frame_buffer_clear(&lb, GRAPHICS_COLOR_WHITE);
    graphics_frame_buffer_draw_line(&lb, 7, 2, 7, 15, GRAPHICS_COLOR_BLACK);
    for (int y = 0; y < B; y++) CHECK(bit(bw, y, 7) == !(y >= 2 && y <= 15));
    CHECK(bit(bw, 8, 6) == 1 && bit(bw, 8, 8) == 1);

    graphics_frame_buffer_clear(&lb, GRAPHICS_COLOR_WHITE);
    graphics_frame_buffer_draw_line(&lb, 3, 3, 13, 13, GRAPHICS_COLOR_BLACK);
    for (int i = 0; i <= 10; i++) CHECK(bit(bw, 3 + i, 3 + i) == 0);
    CHECK(bit(bw, 4, 3) == 1);
    graphics_frame_buffer_clear(&lb, GRAPHICS_COLOR_WHITE);
    graphics_frame_buffer_draw_line(&lb, 13, 3, 3, 13, GRAPHICS_COLOR_BLACK);
    for (int i = 0; i <= 10; i++) CHECK(bit(bw, 3 + i, 13 - i) == 0);

    graphics_frame_buffer_clear(&lb, GRAPHICS_COLOR_WHITE);
    graphics_frame_buffer_draw_rectangle(&lb, 2, 2, 10, 8, GRAPHICS_COLOR_BLACK);
    for (int x = 2; x <= 12; x++) {
      CHECK(bit(bw, 2, x) == 0);
      CHECK(bit(bw, 10, x) == 0);
    }
    for (int y = 2; y <= 10; y++) {
      CHECK(bit(bw, y, 2) == 0);
      CHECK(bit(bw, y, 12) == 0);
    }
    CHECK(bit(bw, 6, 7) == 1); /* interior untouched */
  }

  /* destroy must not free (stack buffer) and just resets */
  graphics_frame_buffer_destroy(&fb);
  CHECK(fb.bw == NULL && fb.width == 0);

  if (failures) {
    printf("%d failure(s)\n", failures);
    return 1;
  }
  printf("test_frame: OK\n");
  return 0;
}

/**
 * @file frame.c
 * @author jdanypa@gmail.com (Elemeants)
 */
#include "frame.h"

#include <stdlib.h>
#include <string.h>

#include "fonts/fonts.h"
#include "utils/defs.h"

#define HORIZONTAL 0
#define VERTICAL 1

/** Private functions */

static inline int16_t _math_calculate_slope_distances(uint16_t dx,
                                                      uint16_t dy) {
  dx = dx == 0 ? 1 : dx;  // Prevent division by zero
  dy = dy == 0 ? 1 : dy;  // Prevent division by zero
  return dy / dx;
}

static inline int16_t _math_calculate_slope_points(uint16_t x1, uint16_t y1,
                                                   uint16_t x2, uint16_t y2) {
  int16_t dx = abs(x2 - x1);
  int16_t dy = abs(y2 - y1);
  return _math_calculate_slope_distances(dx, dy);
}

static inline uint8_t _ensure_bounds(uint16_t x1, uint16_t y1, uint16_t x2,
                                     uint16_t y2, uint16_t width,
                                     uint16_t height) {
  if (x1 >= width || y1 >= height || x2 >= width || y2 >= height) {
    return 0;  // Out of bounds
  }
  return 1;  // Within bounds
}

static inline void _graphics_frame_buffer_draw_bitmap(
    graphics_frame_buffer_t *frame_buffer, uint16_t x, uint16_t y,
    const uint8_t *data, uint16_t width, uint16_t height,
    graphics_color_e color, int invert) {
  for (uint16_t row = 0; row < height; row++) {
    for (uint16_t col = 0; col < width; col++) {
      const uint32_t col_font_idx = (col / 8);
      const uint16_t byte_index = (row * BIT_CAPACITY(width)) + col_font_idx;
      uint8_t font_bitmask = data[byte_index];
      if (invert) {
        font_bitmask = ~font_bitmask;
      }

      const uint8_t bit = (font_bitmask & (1 << (7 - (col % 8)))) != 0;

      if (!bit) {
        continue;  // Skip if the pixel is not set
      }

      graphics_frame_buffer_draw_pixel(frame_buffer, x + col, y + row, color);
    }
  }
}

/** Public functions */

void graphics_frame_buffer_destroy(graphics_frame_buffer_t *frame_buffer) {
  // The plane buffers are owned by the caller (shared DMA chunk): never freed here.
  frame_buffer->bw = NULL;
  frame_buffer->red = NULL;
  frame_buffer->width = 0;
  frame_buffer->height = 0;
  frame_buffer->y_origin = 0;
}

static inline uint16_t _row_bytes(const graphics_frame_buffer_t *fb) {
  return (uint16_t)((fb->width + 7) / 8);
}

// Red bit value that means "red present" (the opposite of EPD_RED_NONE).
#define RED_PRESENT_BIT ((EPD_RED_NONE & 1) ? 0 : 1)

static inline void _put_bit(uint8_t *plane, uint32_t idx, uint8_t mask, int bit) {
  if (bit) {
    plane[idx] |= mask;
  } else {
    plane[idx] &= (uint8_t)~mask;
  }
}

void graphics_frame_buffer_clear(graphics_frame_buffer_t *frame_buffer,
                                 graphics_color_e color) {
  const size_t n = (size_t)_row_bytes(frame_buffer) * frame_buffer->height;
  if (frame_buffer->bw) {
    memset(frame_buffer->bw, color == GRAPHICS_COLOR_BLACK ? 0x00 : 0xFF, n);
  }
  if (frame_buffer->red) {
    memset(frame_buffer->red,
           color == GRAPHICS_COLOR_RED ? (RED_PRESENT_BIT ? 0xFF : 0x00)
                                       : (RED_PRESENT_BIT ? 0x00 : 0xFF),
           n);
  }
}

void graphics_frame_buffer_draw_pixel(graphics_frame_buffer_t *frame_buffer,
                                      uint16_t x, uint16_t y,
                                      graphics_color_e color) {
  if (x >= frame_buffer->width || y < frame_buffer->y_origin ||
      y >= (uint32_t)frame_buffer->y_origin + frame_buffer->height) {
    return;
  }
  const uint32_t idx =
      (uint32_t)(y - frame_buffer->y_origin) * _row_bytes(frame_buffer) + (x >> 3);
  const uint8_t mask = (uint8_t)(0x80 >> (x & 7));

  // BLACK: bw 0. WHITE and RED: bw 1 (red overrides white on the panel).
  if (frame_buffer->bw) {
    _put_bit(frame_buffer->bw, idx, mask, color != GRAPHICS_COLOR_BLACK);
  }
  if (frame_buffer->red) {
    _put_bit(frame_buffer->red, idx, mask,
             color == GRAPHICS_COLOR_RED ? RED_PRESENT_BIT : !RED_PRESENT_BIT);
  }
}

void graphics_frame_buffer_draw_line(graphics_frame_buffer_t *frame_buffer,
                                     uint16_t x1, uint16_t y1, uint16_t x2,
                                     uint16_t y2, graphics_color_e color) {
  if (!_ensure_bounds(x1, y1, x2, y2, frame_buffer->width, EPD_H)) {
    return;  // Out of bounds
  }

  // Bresenham's line algorithm - handles all 8 octants
  int16_t x = x1;
  int16_t y = y1;
  int16_t dx = x2 - x1;
  int16_t dy = y2 - y1;
  int16_t sx = (dx > 0) ? 1 : ((dx < 0) ? -1 : 0);
  int16_t sy = (dy > 0) ? 1 : ((dy < 0) ? -1 : 0);
  int16_t err = (dx > dy) ? (dx / 2) : (dy / 2);

  while (1) {
    graphics_frame_buffer_draw_pixel(frame_buffer, (uint16_t)x, (uint16_t)y, color);

    if (x == x2 && y == y2) break;
    err -= abs(dx);
    err -= abs(dy);
    if (err < 0) {
      if (sx != 0) x += sx;
    } else {
      if (sy != 0) y += sy;
    }
  }
}

void graphics_frame_buffer_draw_rectangle(graphics_frame_buffer_t *frame_buffer,
                                          uint16_t x, uint16_t y,
                                          uint16_t width, uint16_t height,
                                          graphics_color_e color) {
  graphics_frame_buffer_draw_line(frame_buffer, x, y, x + width, y, color);
  graphics_frame_buffer_draw_line(frame_buffer, x, y, x, y + height, color);
  graphics_frame_buffer_draw_line(frame_buffer, x + width, y, x + width,
                                  y + height, color);
  graphics_frame_buffer_draw_line(frame_buffer, x, y + height, x + width,
                                  y + height, color);
}

void graphics_frame_buffer_fill_rectangle(graphics_frame_buffer_t *frame_buffer,
                                          uint16_t x, uint16_t y,
                                          uint16_t width, uint16_t height,
                                          graphics_color_e color) {
  for (uint16_t i = 0; i < width; i++) {
    for (uint16_t j = 0; j < height; j++) {
      graphics_frame_buffer_draw_pixel(frame_buffer, x + i, y + j, color);
    }
  }
}

void graphics_frame_buffer_draw_text(graphics_frame_buffer_t *frame_buffer,
                                     uint16_t x, uint16_t y, const char *text,
                                     graphics_color_e color) {
  uint16_t _x = x;
  for (const char *p = text; *p != '\0'; p++) {
    const uint8_t *data = font16_get_entry(*p);
    _graphics_frame_buffer_draw_bitmap(
        frame_buffer, _x, y, data, font_16.c_width, font_16.c_height, color, 0);
    _x += font_16.c_width;
  }
}

void graphics_frame_buffer_draw_bitmap(graphics_frame_buffer_t *frame_buffer,
                                       uint16_t x, uint16_t y,
                                       const uint8_t *data, uint16_t width,
                                       uint16_t height,
                                       graphics_color_e color) {
  _graphics_frame_buffer_draw_bitmap(frame_buffer, x, y, data, width, height,
                                     color, 1);
}

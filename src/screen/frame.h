/**
 * @file frame.h
 * @author jdanypa@gmail.com (Elemeants)
 * @brief Packed 1bpp band drawing primitives (no ESP-IDF dependencies).
 *
 * A `graphics_frame_buffer_t` is a horizontal band of the screen: `height` rows starting at absolute
 * row `y_origin`, each row `(width + 7) / 8` bytes, MSB first. Drawing uses absolute screen coordinates and
 * is clipped to the band, so the same draw callback can be replayed for every band.
 *
 * `bw` follows the panel convention (bit 1 = white, 0 = black). `red` bit polarity is set by `CFG_DISPLAY_RED_NONE_BYTE`
 * (0xFF: bit 1 = no red, bit 0 = red). Either pointer may be NULL, in which case that plane is not drawn.
 */
#pragma once

#include <stdint.h>

#include "config/display_config.h"

typedef struct {
  uint8_t *bw;
  uint8_t *red;
  uint16_t width;
  uint16_t height;
  uint16_t y_origin;
} graphics_frame_buffer_t;

/**
 * @brief Enumeration of colors supported in the graphics frame buffer.
 *
 * This enum defines a set of colors that can be used for drawing operations.
 */
typedef enum {
  GRAPHICS_COLOR_BLACK,
  GRAPHICS_COLOR_WHITE,
  GRAPHICS_COLOR_RED,
} graphics_color_e;

/**
 * @brief Resets the structure. Does NOT free the plane buffers (they are not owned by the frame).
 */
void graphics_frame_buffer_destroy(graphics_frame_buffer_t *frame_buffer);

/**
 * @brief Clears the band, filling it with the specified color.
 *
 * @param frame_buffer A pointer to the `graphics_frame_buffer_t` structure to be cleared.
 * @param color The color to fill the frame buffer with.
 */
void graphics_frame_buffer_clear(graphics_frame_buffer_t *frame_buffer, graphics_color_e color);

/**
 * @brief Draws a pixel on the frame buffer.
 *
 * @param frame_buffer A pointer to the `graphics_frame_buffer_t` structure to draw on.
 * @param x The x-coordinate of the pixel to draw.
 * @param y The y-coordinate of the pixel to draw.
 * @param color The color of the pixel to draw.
 */
void graphics_frame_buffer_draw_pixel(graphics_frame_buffer_t *frame_buffer, uint16_t x, uint16_t y, graphics_color_e color);

/**
 * @brief Draws a line on the frame buffer.
 *
 * @param frame_buffer A pointer to the `graphics_frame_buffer_t` structure to draw on.
 * @param x1 The x-coordinate of the starting point of the line.
 * @param y1 The y-coordinate of the starting point of the line.
 * @param x2 The x-coordinate of the ending point of the line.
 * @param y2 The y-coordinate of the ending point of the line.
 * @param color The color of the line to draw.
 */
void graphics_frame_buffer_draw_line(graphics_frame_buffer_t *frame_buffer, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, graphics_color_e color);

/**
 * @brief Draws a rectangle on the frame buffer.
 *
 * @param frame_buffer A pointer to the `graphics_frame_buffer_t` structure to draw on.
 * @param x The x-coordinate of the top-left corner of the rectangle.
 * @param y The y-coordinate of the top-left corner of the rectangle.
 * @param width The width of the rectangle.
 * @param height The height of the rectangle.
 * @param color The color of the rectangle to draw.
 */
void graphics_frame_buffer_draw_rectangle(graphics_frame_buffer_t *frame_buffer, uint16_t x, uint16_t y, uint16_t width, uint16_t height, graphics_color_e color);

/**
 * @brief Fills a rectangle on the frame buffer with the specified color.
 *
 * @param frame_buffer A pointer to the `graphics_frame_buffer_t` structure to draw on.
 * @param x The x-coordinate of the top-left corner of the rectangle.
 * @param y The y-coordinate of the top-left corner of the rectangle.
 * @param width The width of the rectangle.
 * @param height The height of the rectangle.
 * @param color The color to fill the rectangle with.
 */
void graphics_frame_buffer_fill_rectangle(graphics_frame_buffer_t *frame_buffer, uint16_t x, uint16_t y, uint16_t width, uint16_t height, graphics_color_e color);

void graphics_frame_buffer_draw_text(graphics_frame_buffer_t *frame_buffer, uint16_t x, uint16_t y, const char *text, graphics_color_e color);

void graphics_frame_buffer_draw_bitmap(graphics_frame_buffer_t *frame_buffer,
                                      uint16_t x, uint16_t y,
                                      const uint8_t *data, uint16_t width, uint16_t height,
                                      graphics_color_e color);

// TODO: Later implementation
void graphics_frame_buffer_draw_circle(graphics_frame_buffer_t *frame_buffer, uint16_t x, uint16_t y, uint16_t radius, graphics_color_e color);
void graphics_frame_buffer_fill_circle(graphics_frame_buffer_t *frame_buffer, uint16_t x, uint16_t y, uint16_t radius, graphics_color_e color);

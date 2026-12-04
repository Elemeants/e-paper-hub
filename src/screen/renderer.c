/**
 * @file renderer.c
 * @author jdanypa@gmail.com (Elemeants)
 */
#include "renderer.h"

#include <esp_log.h>
#include <string.h>

#include "drivers/display/waveshare_42in_spi_driver.h"
#include "utils/timing.h"

/** Private variables */

static const uint16_t internal_width =
    (SCREEN_WIDTH % 8 == 0) ? (SCREEN_WIDTH / 8) : (SCREEN_WIDTH / 8 + 1);
static const uint16_t internal_height = SCREEN_HEIGHT;
static uint8_t renderer_buffer[CALC_INTERNAL_HEIGH*CALC_INTERNAL_WIDTH];

static graphics_frame_buffer_t *frame_buffer = NULL;

/** Private functions */

static void _copy_buffer_to_spi_data(uint8_t *data_buffer, uint16_t width,
                                     uint16_t height, uint8_t mask) {
  memset(data_buffer, 0x00, width * height);

  for (uint16_t j = 0; j < frame_buffer->height; j++) {
    for (uint16_t i = 0; i < frame_buffer->width; i++) {
      uint16_t dst_idx = j * ((frame_buffer->width + 7) / 8) + (i / 8);
      uint8_t bit_mask = 1 << (7 - (i % 8));  // MSB-first for most displays

      if (frame_buffer->buffer[j * frame_buffer->width + i] & mask) {
        data_buffer[dst_idx] |= bit_mask;  // Set bit
      }
    }
  }
}

static void _copy_buffer_to_spi_data_black_reg(uint8_t *data_buffer,
                                               uint16_t width,
                                               uint16_t height) {
  _copy_buffer_to_spi_data(data_buffer, width, height, 0x01);
}

static void _copy_buffer_to_spi_data_red_reg(uint8_t *data_buffer,
                                             uint16_t width, uint16_t height) {
  _copy_buffer_to_spi_data(data_buffer, width, height, 0x02);
}

void _dump_graphics_frame_buffer(uint8_t *data_buffer, uint16_t width,
                                 uint16_t height) {
  printf("Dumping graphics frame buffer:\n");
  for (uint16_t y = 0; y < height; y++) {
    for (uint16_t x = 0; x < width; x++) {
      printf("%02X ", data_buffer[(y * width) + x]);
    }
    printf("\n");
    sleep_ms(10);  // Sleep to avoid flooding the console
  }
  printf("\n");
}

/** Public functions */

void graphics_renderer_attach(graphics_frame_buffer_t *fb) {
  frame_buffer = fb;
}

void graphics_renderer_detach(void) {
  frame_buffer = NULL;
}

void graphics_renderer_update(void) {
  if (frame_buffer == NULL) {
    return;  // No frame buffer attached
  }

  // Full update - clear screen first then update
  ws42_driver_ops_clear_screen();

  _copy_buffer_to_spi_data_black_reg(renderer_buffer, internal_width,
                                     internal_height);
  ws42_driver_send_command(WS42_Driver_CMD_DATA_BW_START);
  ws42_driver_send_data_buffer(renderer_buffer,
                               internal_width * internal_height);

  _copy_buffer_to_spi_data_red_reg(renderer_buffer, internal_width,
                                   internal_height);
  ws42_driver_send_command(WS42_Driver_CMD_DATA_RED_START);
  ws42_driver_send_data_buffer(renderer_buffer,
                               internal_width * internal_height);

  ws42_driver_send_command(WS42_Driver_CMD_DISPLAY_REFRESH);
  sleep_ms(200);
  ws42_driver_wait_busy_ack();
  sleep_ms(2000);
}

void graphics_renderer_update_partial(uint16_t x_start, uint16_t y_start,
                                      uint16_t width, uint16_t height,
                                      bool full_update) {
  if (frame_buffer == NULL) {
    return;  // No frame buffer attached
  }

  // If full_update is true, first clear the screen
  if (full_update) {
    ws42_driver_ops_clear_screen();
  }

  // Copy the relevant portion of the frame buffer to the SPI buffer
  uint8_t partial_black_buffer[(width + 7) / 8 * height];
  uint8_t partial_red_buffer[(width + 7) / 8 * height];

  // Extract the partial region from the frame buffer
  for (uint16_t y = 0; y < height; y++) {
    uint16_t src_y = y_start + y;
    if (src_y >= frame_buffer->height) break;

    uint16_t row_offset = src_y * frame_buffer->width;

    for (uint16_t x = 0; x < width; x++) {
      uint16_t src_x = x_start + x;
      if (src_x >= frame_buffer->width) break;

      uint16_t dst_idx = y * ((width + 7) / 8) + (x / 8);
      uint8_t bit_mask = 1 << (7 - (x % 8));

      // Copy black/white data
      if (frame_buffer->buffer[row_offset + src_x] & 0x01) {
        partial_black_buffer[dst_idx] |= bit_mask;
      } else {
        partial_black_buffer[dst_idx] &= ~bit_mask;
      }

      // Copy red data
      if (frame_buffer->buffer[row_offset + src_x] & 0x02) {
        partial_red_buffer[dst_idx] |= bit_mask;
      } else {
        partial_red_buffer[dst_idx] &= ~bit_mask;
      }
    }
  }

  // Send partial black/white data
  ws42_driver_send_command(WS42_Driver_CMD_DATA_BW_START);
  ws42_driver_wait_busy_ack();
  ws42_driver_send_data_buffer(partial_black_buffer, (uint16_t)((width + 7) / 8 * height));

  // Send partial red data
  ws42_driver_send_command(WS42_Driver_CMD_DATA_RED_START);
  ws42_driver_wait_busy_ack();
  ws42_driver_send_data_buffer(partial_red_buffer, (uint16_t)((width + 7) / 8 * height));

  ws42_driver_send_command(WS42_Driver_CMD_DISPLAY_REFRESH);
  sleep_ms(200);
  ws42_driver_wait_busy_ack();
  sleep_ms(2000);
}

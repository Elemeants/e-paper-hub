/**
 * @file renderer.c
 * @author jdanypa@gmail.com (Elemeants)
 */
#include "renderer.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <string.h>

#include "drivers/display/waveshare_42in_spi_driver.h"

#define BAND_ROWS (EPD_CHUNK_BYTES / EPD_ROW_BYTES)

static const char *TAG = "renderer";

static esp_err_t _send_plane(uint8_t *chunk, bool red, graphics_draw_cb_t draw_cb,
                             void *ctx) {
  graphics_frame_buffer_t fb = {
      .bw = red ? NULL : chunk,
      .red = red ? chunk : NULL,
      .width = EPD_W,
      .height = BAND_ROWS,
      .y_origin = 0,
  };

  for (uint16_t y = 0; y < EPD_H; y += BAND_ROWS) {
    fb.y_origin = y;
    memset(chunk, red ? EPD_RED_NONE : EPD_BW_WHITE, EPD_CHUNK_BYTES);
    draw_cb(&fb, ctx);
    esp_err_t err = ws42_driver_send_data_buffer(chunk, EPD_CHUNK_BYTES);
    if (err != ESP_OK) {
      return err;
    }
  }
  return ESP_OK;
}

esp_err_t graphics_renderer_render(graphics_draw_cb_t draw_cb, void *ctx) {
  uint8_t *chunk = heap_caps_malloc(EPD_CHUNK_BYTES, MALLOC_CAP_DMA);
  if (!chunk) {
    ESP_LOGE(TAG, "No memory for the DMA chunk");
    return ESP_ERR_NO_MEM;
  }

  esp_err_t err = ws42_driver_wake();
  if (err == ESP_OK) {
    ws42_driver_begin_bw();
    err = _send_plane(chunk, false, draw_cb, ctx);
  }
  if (err == ESP_OK) {
    ws42_driver_begin_red();
    err = _send_plane(chunk, true, draw_cb, ctx);
  }
  if (err == ESP_OK) {
    err = ws42_driver_refresh();
  }
  ws42_driver_sleep();

  free(chunk);
  return err;
}

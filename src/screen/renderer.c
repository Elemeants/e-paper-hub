/**
 * @file renderer.c
 * @author jdanypa@gmail.com (Elemeants)
 */
#include "renderer.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <string.h>

#include "drivers/display/waveshare_42in_spi_driver.h"

static const char *TAG = "renderer";

static esp_err_t _send_plane(uint8_t *chunk, bool red, graphics_draw_cb_t draw_cb,
                             void *ctx) {
  graphics_frame_buffer_t fb = {
      .bw = red ? NULL : chunk,
      .red = red ? chunk : NULL,
      .width = CFG_DISPLAY_W,
      .height = CFG_RENDER_BAND_ROWS,
      .y_origin = 0,
  };

  for (uint16_t y = 0; y < CFG_DISPLAY_H; y += CFG_RENDER_BAND_ROWS) {
    fb.y_origin = y;
    memset(chunk, red ? CFG_DISPLAY_RED_NONE_BYTE : CFG_DISPLAY_BW_WHITE_BYTE, CFG_RENDER_CHUNK_BYTES);
    draw_cb(&fb, ctx);
    esp_err_t err = ws42_driver_send_data_buffer(chunk, CFG_RENDER_CHUNK_BYTES);
    if (err != ESP_OK) {
      return err;
    }
  }
  return ESP_OK;
}

esp_err_t graphics_renderer_render(graphics_draw_cb_t draw_cb, void *ctx) {
  uint8_t *chunk = heap_caps_malloc(CFG_RENDER_CHUNK_BYTES, MALLOC_CAP_DMA);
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

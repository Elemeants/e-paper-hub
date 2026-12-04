/**
 * @file renderer.h
 * @author jdanypa@gmail.com (Elemeants)
 * @brief Band renderer: draws UI content into a 20-row band and streams it to the panel.
 */
#pragma once

#include <stdbool.h>

#include <esp_err.h>

#include "epd/epd_stream.h"
#include "frame.h"

#define SCREEN_HEIGHT EPD_H
#define SCREEN_WIDTH EPD_W

/**
 * @brief Draw callback. Called once per band and plane with absolute screen coordinates; drawing outside the
 * band is clipped, so the callback must be repeatable (same output every call).
 */
typedef void (*graphics_draw_cb_t)(graphics_frame_buffer_t *fb, void *ctx);

/**
 * @brief Renders a full screen: wake, black plane band by band, red plane band by band, refresh, sleep.
 *
 * Uses one DMA chunk of EPD_CHUNK_BYTES allocated for the duration of the call.
 *
 * @return ESP_OK, ESP_ERR_NO_MEM, or the failing driver error
 */
esp_err_t graphics_renderer_render(graphics_draw_cb_t draw_cb, void *ctx);

/**
 * @file main.c
 * @author jdanypa@gmail.com (Elemeants)
 * @brief Main application file
 *
 * This file contains the main application logic for the InkPortrait project.
 * It initializes the Waveshare 4.2 inch SPI display and the MAX17048 battery
 * driver.
 */
#include <stdio.h>

#include "drivers/battery/max17048_i2c_driver.h"
#include "drivers/display/waveshare_42in_spi_driver.h"
#include "drivers/sdcard/sd_spi_driver.h"
#include "config/app_config.h"
#include "config/battery_config.h"
#include "config/board_pins.h"
#include "config/display_config.h"
#include "config/storage_config.h"
#include "utils/timing.h"
#include "esp_log.h"
#include "hub.h"

static const char* TAG = "main";

static const e_paper_hub_peripherals_config_t global_device_configs = {
  .screen_config = {
    .height = CFG_DISPLAY_H,
    .width = CFG_DISPLAY_W,
    .spi_clk_pin = (gpio_num_t)CFG_PIN_EPD_CLK,
    .spi_mosi_pin = (gpio_num_t)CFG_PIN_EPD_MOSI,
    .spi_miso_pin = (gpio_num_t)CFG_PIN_EPD_MISO,
    .spi_cs_pin = (gpio_num_t)CFG_PIN_EPD_CS,
    .gpio_busy_pin = (gpio_num_t)CFG_PIN_EPD_BUSY,
    .gpio_rst_pin = (gpio_num_t)CFG_PIN_EPD_RST,
    .gpio_dc_pin = (gpio_num_t)CFG_PIN_EPD_DC,
    .spi_bus = CFG_BUS_EPD_HOST,
  },
  .sdcard_config = {
    .host = CFG_BUS_SD_HOST,
    .clk_pin = (gpio_num_t)CFG_PIN_SD_CLK,
    .mosi_pin = (gpio_num_t)CFG_PIN_SD_MOSI,
    .miso_pin = (gpio_num_t)CFG_PIN_SD_MISO,
    .cs_pin = (gpio_num_t)CFG_PIN_SD_CS,
    .freq_khz = CFG_STORAGE_SPI_FREQ_KHZ,
    .max_transfer_sz = CFG_STORAGE_SPI_MAX_TRANSFER_BYTES,
    .max_files = CFG_STORAGE_MAX_OPEN_FILES,
    .mount_point = CFG_STORAGE_MOUNT_POINT,
  },
  .battery_reader_config = {
    .sda_pin = (gpio_num_t)CFG_PIN_I2C_SDA,
    .scl_pin = (gpio_num_t)CFG_PIN_I2C_SCL,
    .i2c_port = (i2c_port_t)CFG_BATTERY_I2C_PORT,
    .scl_speed_hz = CFG_BATTERY_I2C_FREQ_HZ,
    .enable_pullup = CFG_BATTERY_I2C_INTERNAL_PULLUP,
    .probe_timeout_ms = CFG_BATTERY_PROBE_TIMEOUT_MS,
    .xfer_timeout_ms = CFG_BATTERY_XFER_TIMEOUT_MS,
  }
};


void app_main() {
  hub_initialize(global_device_configs);

  printf("Battery Percentage: %d%%\n", max17048_i2c_driver_get_batt_percent());

  if (!hub_is_ready()) {
    ESP_LOGE(TAG, "Screen or SD card unavailable, not rendering");
    return;
  }

  while (1) {
    hub_render_next_image();
    sleep_ms(CFG_APP_IMAGE_PERIOD_MS);
  }
}

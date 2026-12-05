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
#include "config/display_config.h"
#include "config/storage_config.h"
#include "utils/timing.h"
#include "esp_log.h"
#include "hub.h"

static const e_paper_hub_peripherals_config_t global_device_configs = {
  .screen_config = {
    .height = CFG_DISPLAY_H,
    .width = CFG_DISPLAY_W,
    .spi_clk_pin = GPIO_NUM_19,
    .spi_mosi_pin = GPIO_NUM_23,
    .spi_miso_pin = -1,
    .spi_cs_pin = GPIO_NUM_22,
    .gpio_busy_pin = GPIO_NUM_25,
    .gpio_rst_pin = GPIO_NUM_26,
    .gpio_dc_pin = GPIO_NUM_27,
    .spi_bus = SPI2_HOST,
  },
  .sdcard_config = {
    .host = SPI3_HOST,
    .clk_pin = GPIO_NUM_5,
    .mosi_pin = GPIO_NUM_17,
    .miso_pin = GPIO_NUM_16,
    .cs_pin = GPIO_NUM_18,
    .freq_khz = CFG_STORAGE_SPI_FREQ_KHZ,
    .max_transfer_sz = CFG_STORAGE_SPI_MAX_TRANSFER_BYTES,
    .max_files = CFG_STORAGE_MAX_OPEN_FILES,
    .mount_point = CFG_STORAGE_MOUNT_POINT,
  },
  .battery_reader_config = {
    .sda_pin = GPIO_NUM_14,
    .scl_pin = GPIO_NUM_13,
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
    ESP_LOGE("main", "Screen or SD card unavailable, not rendering");
    return;
  }

  while (1) {
    hub_render_next_image();
    sleep_ms(CFG_APP_IMAGE_PERIOD_MS);
  }
}

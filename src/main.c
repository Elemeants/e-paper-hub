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
#include "config/board_pins.h"
#include "config/config.h"
#include "utils/timing.h"
#include "esp_log.h"
#include "hub.h"
#include "ble/ble_service.h"
#include "status/device_status.h"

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


/** Private functions */

/** Non-aborting battery read; publishes the value and the sensor status. */
static void _poll_battery(void) {
  uint8_t pct = 0;
  if (max17048_i2c_driver_read_percent(&pct) == ESP_OK) {
    printf("Battery Percentage: %d%%\n", pct);
    device_status_set_battery(pct, 0);
    device_status_set_batt_status(ESP_OK);
  } else {
    ESP_LOGW(TAG, "Battery read failed, keeping the last value");
    device_status_set_batt_status(ESP_FAIL);
  }
}

/**
 * Sleeps `total_ms` in CFG_APP_MAIN_SLICE_MS slices and polls the battery every
 * CFG_APP_BATT_POLL_PERIOD_MS. I2C is only ever touched from this task.
 */
static void _wait_and_poll(uint32_t total_ms) {
  static uint32_t since_poll_ms = 0;
  for (uint32_t waited = 0; waited < total_ms; waited += CFG_APP_MAIN_SLICE_MS) {
    sleep_ms(CFG_APP_MAIN_SLICE_MS);
    since_poll_ms += CFG_APP_MAIN_SLICE_MS;
    if (since_poll_ms >= CFG_APP_BATT_POLL_PERIOD_MS) {
      since_poll_ms = 0;
      _poll_battery();
    }
  }
}

/** Public functions */

void app_main() {
  device_status_init();
  hub_initialize(global_device_configs);

  device_status_set_hw(e_paper_hub_dev.status.screen_status,
                       e_paper_hub_dev.status.sdcard_status,
                       e_paper_hub_dev.status.batt_sensor_status, !hub_is_ready());
  _poll_battery();
  device_status_set_image(0, hub_get_image_count(), "", DEVICE_RENDER_IDLE);

  // BLE starts before the ready check so a broken unit stays diagnosable.
  // A BLE failure never stops the image loop.
  if (ble_service_start() != ESP_OK) {
    ESP_LOGE(TAG, "BLE unavailable, continuing without it");
  }

  if (!hub_is_ready()) {
    ESP_LOGE(TAG, "Screen or SD card unavailable, not rendering");
    while (1) {
      _wait_and_poll(CFG_APP_BATT_POLL_PERIOD_MS);
    }
  }

  while (1) {
    hub_render_next_image();
    _poll_battery();
    _wait_and_poll(CFG_APP_IMAGE_PERIOD_MS);
  }
}

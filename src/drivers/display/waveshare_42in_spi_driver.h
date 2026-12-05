/**
 * @file waveshare_42in_spi_driver.h
 * @author jdanypa@gmail.com (Elemeants)
 * @brief Waveshare 4.2 inch SPI display driver
 *
 * This is a driver for the Waveshare 4.2 inch SPI display it supports both black/white and red color.
 * It is intended to be used with an ESP32 microcontroller, as it utilizes the ESP-IDF framework's SPI and GPIO HAL
 * interfaces.
 *
 * This driver describes the commands exposed at the datasheet, and provides functions to initialize the display.
 *
 * Initialization example:
 * ```c
 * ws42_driver_config_t config = {
 *   // Set the width and height according to your display's specifications
 *   .width = 400,
 *   .height = 300,
 *
 *   // Define the GPIO pins used for SPI communication and control signals
 *   .spi_miso_pin = -1,  // not connected (GPIO25 is BUSY)
 *   .spi_mosi_pin = GPIO_NUM_23,
 *   .spi_clk_pin = GPIO_NUM_19,
 *   .spi_cs_pin = GPIO_NUM_22,
 *   .gpio_busy_pin = GPIO_NUM_25,
 *   .gpio_rst_pin = GPIO_NUM_26,
 *   .gpio_dc_pin = GPIO_NUM_27,
 *   .spi_bus = SPI2_HOST
 * };
 *
 * ws42_driver_init(config);
 * ```
 *
 * Pin numbers live in src/config/board_pins.h; see src/main.c for the real initializer.
 *
 * Datasheet: https://www.waveshare.net/w/upload/8/88/UC8176.pdf
 */
#pragma once

#include <stddef.h>
#include <driver/gpio.h>
#include <esp_err.h>
#include <driver/spi_master.h>
#include "utils/defs.h"

/**
 * @brief Command enumeration for the WS42 display driver
 * This enumeration defines the various commands that can be sent to the WS42 display.
 * And was taken from the official datasheet.
 */
typedef enum {
  WS42_Driver_CMD_PANEL_SETTINGS  = 0x00,
  WS42_Driver_CMD_POWER_SETTINGS  = 0x01,
  WS42_Driver_CMD_POWER_OFF       = 0x02,
  WS42_Driver_CMD_POWER_OFF_SEQ   = 0x03,
  WS42_Driver_CMD_POWER_ON        = 0x04,
  WS42_Driver_CMD_POWER_ON_MES    = 0x05,
  WS42_Driver_CMD_BOOSTER_SOFT_ST = 0x06,
  WS42_Driver_CMD_DEEP_SLEEP      = 0x07,
  WS42_Driver_CMD_DATA_BW_START   = 0x10,
  WS42_Driver_CMD_DATA_STOP       = 0x11,
  WS42_Driver_CMD_DISPLAY_REFRESH = 0x12,
  WS42_Driver_CMD_DATA_RED_START  = 0x13,
  WS42_Driver_CMD_PLL_CONTROL     = 0x30,
  WS42_Driver_CMD_TEMP_SENSOR_CAL = 0x40,
  WS42_Driver_CMD_TEMP_SENSOR_SEL = 0x41,
  WS42_Driver_CMD_TEMP_WRITE      = 0x42,
  WS42_Driver_CMD_TEMP_READ       = 0x43,
  WS42_Driver_CMD_VCOM_SET        = 0x50,
  WS42_Driver_CMD_LOW_PWR_DETECT  = 0x51,
  WS42_Driver_CMD_TCON_SETTING    = 0x60,
  WS42_Driver_CMD_RESOLUTION_SET  = 0x61,
  WS42_Driver_CMD_GSST_SETTING    = 0x65,
  WS42_Driver_CMD_GET_REVISION    = 0x70,
  WS42_Driver_CMD_GET_BUSY        = 0x71,
  WS42_Driver_CMD_AUTO_MEASURE_VCOM = 0x80,
  WS42_Driver_CMD_VCOM_VALUE      = 0x81,
  WS42_Driver_CMD_VCOM_DC_SET     = 0x82,
  WS42_Driver_CMD_PARTIAL_WINDOW  = 0x90,
  WS42_Driver_CMD_PARTIAL_IN      = 0x91,
  WS42_Driver_CMD_PARTIAL_OUT     = 0x92,
  WS42_Driver_CMD_PROGRAM_MODE    = 0xA0,
  WS42_Driver_CMD_ACTIVE_PROG     = 0xA1,
  WS42_Driver_CMD_READ_OTP        = 0xA2,
  WS42_Driver_CMD_CASCADE_SETTING = 0xE0,
  WS42_Driver_CMD_POWER_SAVING    = 0xE3,
  WS42_Driver_CMD_LPD_SELECT      = 0xE4,
  WS42_Driver_CMD_FORCE_TEMP      = 0xE5,
} ws42_driver_cmd_e;

/**
 * @brief Structure that defines the screen dimensions and GPIO pin configuration for the ESP32 SPI interface.
 */
typedef struct {
  /**
   * @brief Width of the display in pixels
   */
  uint16_t width;

  /**
   * @brief Height of the display in pixels
   */
  uint16_t height;

  /**
   * @brief GPIO pin connected to the SPI MISO (Master In Slave Out) line
   */
  gpio_num_t spi_miso_pin;

  /**
   * @brief GPIO pin connected to the SPI MOSI (Master Out Slave In) line
   */
  gpio_num_t spi_mosi_pin;

  /**
   * @brief GPIO pin connected to the SPI Clock line
   */
  gpio_num_t spi_clk_pin;

  /**
   * @brief GPIO pin connected to the SPI Chip Select (CS) line
   */
  gpio_num_t spi_cs_pin;

  /**
   * @brief GPIO pin connected to the display busy signal, this signal indicates when the display is busy processing
   * data and should not be sent new commands.
   *
   * GPIO is configured as input, and the busy state is indicated by a low level on this pin.
   */
  gpio_num_t gpio_busy_pin;

  /**
   * @brief GPIO pin connected to the display reset signal, used to reset the display hardware.
   * GPIO is configured as output, and should be driven low to reset the display.
   */
  gpio_num_t gpio_rst_pin;

  /**
   * @brief GPIO pin connected to the display data/command control line, used to switch between sending data and
   * commands to the display.
   * GPIO is configured as output, and should be driven high to send data and low to send commands.
   */
  gpio_num_t gpio_dc_pin;

  /**
   * @brief SPI bus to use for communication with the display, typically SPI2_HOST on the ESP32.
   */
  spi_host_device_t spi_bus;
} ws42_driver_config_t;

/**
 * @brief Initializes GPIO and the SPI bus/device only. The panel is not touched.
 *
 * Call ws42_driver_wake() before each update.
 *
 * @return ESP_OK, or ESP_FAIL if the SPI bus/device could not be set up
 */
uint8_t ws42_driver_init(const ws42_driver_config_t);

/**
 * @brief Waits until BUSY is high (idle), polling with GET_STATUS (0x71) every 100 ms.
 *
 * @param timeout_ms Maximum wait (2000 normally, 30000 for a refresh)
 * @return ESP_OK, or ESP_ERR_TIMEOUT
 */
esp_err_t ws42_driver_wait_busy_ack(uint32_t timeout_ms);

/** @brief Hardware reset pulse (RST 1/200 ms, 0/10 ms, 1/200 ms). */
void ws42_driver_hard_reset(void);

/**
 * @brief Wakes the panel: hard reset, 0x06 booster {17,17,17}, 0x04 power on + wait, 0x00 panel setting {0x0F}.
 */
esp_err_t ws42_driver_wake(void);

/** @brief Starts the black/white plane write (0x10). Follow with one full plane (CFG_DISPLAY_PLANE_BYTES). */
void ws42_driver_begin_bw(void);

/** @brief Starts the red plane write (0x13). Follow with one full plane (CFG_DISPLAY_PLANE_BYTES). */
void ws42_driver_begin_red(void);

/** @brief Full refresh (0x12) and wait for BUSY (up to 30 s; a B/W/R refresh takes ~15 s). */
esp_err_t ws42_driver_refresh(void);

/** @brief Powers the panel down: 0x50 {0xF7}, 0x02, wait, 0x07 {0xA5}. Needs wake() again afterwards. */
esp_err_t ws42_driver_sleep(void);

/**
 * @brief Sends a ws42_driver_cmd_e command to the display.
 *
 * @note This function sends a command byte to the display using the SPI interface, and sets the DC pin to LOW.
 */
void ws42_driver_send_command(ws42_driver_cmd_e);

/**
 * @brief Sends a data byte to the display.
 *
 * @note This function sends a data byte to the display using the SPI interface, and sets the DC pin to HIGH.
 */
void ws42_driver_send_data(uint8_t);

/**
 * @brief Sends a data buffer to the display (DMA-capable memory).
 *
 * @return ESP_ERR_INVALID_SIZE if data_length exceeds the bus max transfer (CFG_DISPLAY_SPI_MAX_TRANSFER_BYTES)
 */
esp_err_t ws42_driver_send_data_buffer(const uint8_t* data, size_t data_length);

/** @brief `epd_sink_fn` adapter: forwards a chunk to ws42_driver_send_data_buffer (ctx unused). */
int ws42_driver_stream_sink(void* ctx, const uint8_t* buf, size_t n);

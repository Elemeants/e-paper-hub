/**
 * @file waveshare_42in_spi_driver.c
 * @author jdanypa@gmail.com (Elemeants)
 */
#include "waveshare_42in_spi_driver.h"

#include <esp_attr.h>
#include <stdio.h>
#include <string.h>

#include "utils/timing.h"

#define WAIT_BUSY 1
#define NOT_WAIT_BUSY 0
#define NOTHING 0x00

/** Init sequence helpers */

typedef struct {
  uint8_t cmd;
  uint8_t data_len;
  uint8_t wait_busy;

  uint8_t data[16];
} ws42_driver_init_table_entry_t;

static const ws42_driver_init_table_entry_t _ws42_driver_init_seq[] =
    {
        {WS42_Driver_CMD_POWER_ON, 0, WAIT_BUSY, {NOTHING}},
        {WS42_Driver_CMD_PANEL_SETTINGS, 1, NOT_WAIT_BUSY, {0x0F}},
};

/** Private variables */

static ws42_driver_config_t driver_config;
static spi_device_handle_t screen_spi_handler;

/** Private function declarations */

static spi_bus_config_t ws42_driver_get_spi_bus_config(void) {
  spi_bus_config_t buscfg = {.miso_io_num = driver_config.spi_miso_pin,
                             .mosi_io_num = driver_config.spi_mosi_pin,
                             .sclk_io_num = driver_config.spi_clk_pin,
                             .quadwp_io_num = -1,
                             .quadhd_io_num = -1,
                             .max_transfer_sz = 16384};
  return buscfg;
}

static void IRAM_ATTR
__handle_data_command_pre_transmision(spi_transaction_t* trans) {
  int dc = (int)trans->user;
  gpio_set_level(driver_config.gpio_dc_pin, dc);
}

static spi_device_interface_config_t ws42_driver_get_spi_device_config(void) {
  spi_device_interface_config_t devcfg = {
      .clock_speed_hz = SPI_MASTER_FREQ_26M,
      .mode = 0,
      .spics_io_num = driver_config.spi_cs_pin,
      .queue_size = 12,
      .pre_cb = __handle_data_command_pre_transmision,
  };
  return devcfg;
}

static void _ws42_driver_init_gpio(void) {
  gpio_config_t pin;

  // RST pin - OUTPUT with pull-up
  pin.intr_type = GPIO_INTR_DISABLE;
  pin.mode = GPIO_MODE_OUTPUT;
  pin.pull_up_en = ENABLE;
  pin.pull_down_en = DISABLE;
  pin.pin_bit_mask = _BIT(driver_config.gpio_rst_pin);
  gpio_config(&pin);

  // DC pin - OUTPUT
  pin.intr_type = GPIO_INTR_DISABLE;
  pin.mode = GPIO_MODE_OUTPUT;
  pin.pull_up_en = DISABLE;
  pin.pull_down_en = DISABLE;
  pin.pin_bit_mask = _BIT(driver_config.gpio_dc_pin);
  gpio_config(&pin);

  // BUSY pin - INPUT with pull-up to detect LOW signal
  pin.intr_type = GPIO_INTR_DISABLE;
  pin.mode = GPIO_MODE_INPUT;
  pin.pull_up_en = ENABLE;  // FIX: Add pull-up for proper BUSY detection
  pin.pull_down_en = DISABLE;
  pin.pin_bit_mask = _BIT(driver_config.gpio_busy_pin);
  gpio_config(&pin);

  gpio_set_level(driver_config.gpio_rst_pin, 1);
  gpio_set_level(driver_config.gpio_dc_pin, 0);
}

static void _ws42_driver_send_reset(void) {
  // Send software reset command (0x12)
  ws42_driver_send_command(0x12);
  sleep_ms(20);
}

static void _ws42_driver_exec_init_table(void) {
  for (uint8_t tb_idx = 0; tb_idx < ARRAY_SIZE(_ws42_driver_init_seq); tb_idx++) {
    const ws42_driver_init_table_entry_t entry = _ws42_driver_init_seq[tb_idx];

    ws42_driver_send_command((ws42_driver_cmd_e)entry.cmd);

    for (uint8_t data_idx = 0; data_idx < entry.data_len; data_idx++) {
      ws42_driver_send_data(entry.data[data_idx]);
    }

    if (entry.wait_busy) {
      ws42_driver_wait_busy_ack();
    }
  }

  ws42_driver_wait_busy_ack();
}

static void _ws42_driver_spi_send_byte(const uint8_t data, const uint8_t data_command,
                                       bool keep_cs_active) {
  esp_err_t error;
  spi_transaction_t t;
  memset(&t, 0, sizeof(t));

  t.length = BYTE_BITS;
  t.tx_buffer = &data;
  t.user = (void*)data_command;
  if (keep_cs_active) {
    t.flags = SPI_TRANS_CS_KEEP_ACTIVE;
  }

  error = spi_device_polling_transmit(screen_spi_handler, &t);
  if (error != ESP_OK) {
    ESP_LOGE(TAG, "SPI transmit error: %d", error);
  }
}

static void _ws42_driver_init_spi_device(void) {
  const spi_bus_config_t buscfg = ws42_driver_get_spi_bus_config();
  const spi_device_interface_config_t devcfg =
      ws42_driver_get_spi_device_config();
  spi_device_handle_t spi;
  esp_err_t ret;

  ret = spi_bus_initialize(driver_config.spi_bus, &buscfg, SPI_DMA_CH_AUTO);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "SPI bus init error: %d", ret);
    return;
  }

  ret = spi_bus_add_device(driver_config.spi_bus, &devcfg, &spi);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "SPI device add error: %d", ret);
    return;
  }

  screen_spi_handler = spi;  // FIX: Only set if successful
}

/** Public function declarations */

/** Partial refresh configuration structure */
typedef struct {
  uint16_t x_start;
  uint16_t y_start;
  uint16_t x_end;
  uint16_t y_end;
} ws42_partial_refresh_config_t;

/**
 * @brief Performs a partial window update on the display
 *
 * This function only updates the specified rectangular region of the display,
 * which is significantly faster than updating the entire screen.
 *
 * @param config Partial refresh configuration
 * @return ESP_OK on success, ESP_FAIL on error
 */
esp_err_t ws42_driver_partial_refresh(const ws42_partial_refresh_config_t config);

/**
 * @brief Clears the entire display by filling with white color
 */
void ws42_driver_ops_clear_screen(void);

uint8_t ws42_driver_init(const ws42_driver_config_t config) {
  driver_config = config;

  _ws42_driver_init_gpio();
  _ws42_driver_init_spi_device();
  ws42_driver_hard_reset();
  sleep_ms(1000);
  _ws42_driver_exec_init_table();

  return ESP_OK;
}

void ws42_driver_hard_reset(void) {
  gpio_set_level(driver_config.gpio_rst_pin, 1);
  sleep_ms(200);
  gpio_set_level(driver_config.gpio_rst_pin, 0);
  sleep_ms(10);
  gpio_set_level(driver_config.gpio_rst_pin, 1);
  sleep_ms(200);
  ws42_driver_wait_busy_ack();
}

void ws42_driver_wait_busy_ack() {
  uint32_t timeout = 1000;  // 1 second timeout
  uint32_t elapsed = 0;
  uint32_t tick = 20;  // Check every 20ms

  do {
    ws42_driver_send_command(WS42_Driver_CMD_GET_BUSY);
    sleep_ms(tick);
    elapsed += tick;

    // FIX: Add timeout to prevent infinite loop
    if (elapsed >= timeout) {
      ESP_LOGE(TAG, "Display busy timeout exceeded!");
      break;
    }
  } while (!(gpio_get_level(driver_config.gpio_busy_pin)));
  sleep_ms(20);
}

void ws42_driver_send_command(ws42_driver_cmd_e cmd) {
  _ws42_driver_spi_send_byte((const uint8_t)cmd, 0, false);
}

void ws42_driver_send_data(uint8_t data) {
  _ws42_driver_spi_send_byte(data, 1, false);
}

void ws42_driver_send_data_buffer(uint8_t* data, uint16_t data_length) {
  esp_err_t error;
  spi_transaction_t t;

  memset(&t, 0, sizeof(t));
  t.length = BYTE_BITS * data_length;
  t.tx_buffer = data;
  t.user = (void*)1;
  error = spi_device_polling_transmit(screen_spi_handler, &t);
  if (error != ESP_OK) {
    ESP_LOGE(TAG, "SPI buffer transmit error: %d", error);
  }
}

/**
 * @brief Performs a partial window update
 *
 * This function only updates the specified rectangular region of the display,
 * which is significantly faster than updating the entire screen.
 */
esp_err_t ws42_driver_partial_refresh(const ws42_partial_refresh_config_t config) {
  ws42_driver_cmd_e cmds[] = {
    WS42_Driver_CMD_PARTIAL_WINDOW,
    WS42_Driver_CMD_PARTIAL_IN,
    WS42_Driver_CMD_PARTIAL_OUT,
    WS42_Driver_CMD_DISPLAY_REFRESH,
  };

  // Set partial window boundaries (using x1, y1, width, height format)
  uint8_t width = (config.x_end > config.x_start) ? (config.x_end - config.x_start + 1) : 1;
  uint8_t height = (config.y_end > config.y_start) ? (config.y_end - config.y_start + 1) : 1;

  // Send PARTIAL_WINDOW command with x1, y1, width, height
  ws42_driver_send_command(WS42_Driver_CMD_PARTIAL_WINDOW);
  ws42_driver_send_data(config.x_start & 0xFF);
  ws42_driver_send_data((config.x_start >> 8) & 0xFF);
  ws42_driver_send_data(config.y_start & 0xFF);
  ws42_driver_send_data((config.y_start >> 8) & 0xFF);
  ws42_driver_send_data(width & 0xFF);
  ws42_driver_send_data((width >> 8) & 0xFF);
  ws42_driver_send_data(height & 0xFF);
  ws42_driver_send_data((height >> 8) & 0xFF);

  ws42_driver_wait_busy_ack();

  // Send PARTIAL_IN command with x1, y1, width, height
  ws42_driver_send_command(WS42_Driver_CMD_PARTIAL_IN);
  ws42_driver_send_data(config.x_start & 0xFF);
  ws42_driver_send_data((config.x_start >> 8) & 0xFF);
  ws42_driver_send_data(config.y_start & 0xFF);
  ws42_driver_send_data((config.y_start >> 8) & 0xFF);
  ws42_driver_send_data(width & 0xFF);
  ws42_driver_send_data((width >> 8) & 0xFF);
  ws42_driver_send_data(height & 0xFF);
  ws42_driver_send_data((height >> 8) & 0xFF);

  ws42_driver_wait_busy_ack();

  // Send PARTIAL_OUT command with x2, y2, width, height
  ws42_driver_send_command(WS42_Driver_CMD_PARTIAL_OUT);
  ws42_driver_send_data((config.x_start + width - 1) & 0xFF);
  ws42_driver_send_data(((config.x_start + width - 1) >> 8) & 0xFF);
  ws42_driver_send_data((config.y_start + height - 1) & 0xFF);
  ws42_driver_send_data(((config.y_start + height - 1) >> 8) & 0xFF);
  ws42_driver_send_data(width & 0xFF);
  ws42_driver_send_data((width >> 8) & 0xFF);
  ws42_driver_send_data(height & 0xFF);
  ws42_driver_send_data((height >> 8) & 0xFF);

  ws42_driver_wait_busy_ack();

  // Send DISPLAY_REFRESH to apply the partial update
  ws42_driver_send_command(WS42_Driver_CMD_DISPLAY_REFRESH);
  ws42_driver_wait_busy_ack();

  return ESP_OK;
}

/**
 * @brief Clears the entire display by filling with white color
 */
void ws42_driver_ops_clear_screen(void) {
  ws42_driver_send_command(WS42_Driver_CMD_POWER_OFF);
  ws42_driver_wait_busy_ack();

  // Send DATA_BW_START command
  ws42_driver_send_command(WS42_Driver_CMD_DATA_BW_START);
  ws42_driver_wait_busy_ack();

  // Fill entire screen with white (0xFF)
  uint8_t white_data[75000];  // 250 x 300 = 75,000 bytes
  memset(white_data, 0xFF, sizeof(white_data));

  ws42_driver_send_data_buffer(white_data, sizeof(white_data) / sizeof(uint8_t));
  ws42_driver_wait_busy_ack();

  // Send DATA_STOP
  ws42_driver_send_command(WS42_Driver_CMD_DATA_STOP);
  ws42_driver_wait_busy_ack();

  // Send POWER_ON
  ws42_driver_send_command(WS42_Driver_CMD_POWER_ON);
  ws42_driver_wait_busy_ack();
}

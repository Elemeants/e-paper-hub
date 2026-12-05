/**
 * @file waveshare_42in_spi_driver.c
 * @author jdanypa@gmail.com (Elemeants)
 */
#include "waveshare_42in_spi_driver.h"

#include <esp_attr.h>
#include <esp_log.h>
#include <stdio.h>
#include <string.h>

#include "config/display_config.h"
#include "utils/timing.h"

#define WAIT_BUSY 1
#define NOT_WAIT_BUSY 0
#define NOTHING 0x00

/** UC8176 command payloads */

#define UC8176_BOOSTER_SOFT_START_PHASE 0x17 /* same value for phases A, B and C */
#define UC8176_PANEL_SETTING_BWR_LUT_OTP 0x0F
#define UC8176_VCOM_DATA_INTERVAL_SLEEP 0xF7
#define UC8176_DEEP_SLEEP_CHECK_CODE 0xA5

/** Init sequence helpers */

typedef struct {
  uint8_t cmd;
  uint8_t data_len;
  uint8_t wait_busy;

  uint8_t data[16];
} ws42_driver_init_table_entry_t;

static const ws42_driver_init_table_entry_t _ws42_driver_init_seq[] =
    {
        {WS42_Driver_CMD_BOOSTER_SOFT_ST, 3, NOT_WAIT_BUSY, {UC8176_BOOSTER_SOFT_START_PHASE, UC8176_BOOSTER_SOFT_START_PHASE,
                                             UC8176_BOOSTER_SOFT_START_PHASE}},
        {WS42_Driver_CMD_POWER_ON, 0, WAIT_BUSY, {NOTHING}},
        {WS42_Driver_CMD_PANEL_SETTINGS, 1, NOT_WAIT_BUSY, {UC8176_PANEL_SETTING_BWR_LUT_OTP}},
};

/** Private variables */

static const char* TAG = "ws42";
static ws42_driver_config_t driver_config;
static spi_device_handle_t screen_spi_handler;

/** Private function declarations */

static spi_bus_config_t ws42_driver_get_spi_bus_config(void) {
  spi_bus_config_t buscfg = {.miso_io_num = driver_config.spi_miso_pin,
                             .mosi_io_num = driver_config.spi_mosi_pin,
                             .sclk_io_num = driver_config.spi_clk_pin,
                             .quadwp_io_num = -1,
                             .quadhd_io_num = -1,
                             .max_transfer_sz = CFG_DISPLAY_SPI_MAX_TRANSFER_BYTES};
  return buscfg;
}

static void IRAM_ATTR
__handle_data_command_pre_transmision(spi_transaction_t* trans) {
  int dc = (int)(uintptr_t)trans->user;
  gpio_set_level(driver_config.gpio_dc_pin, dc);
}

static spi_device_interface_config_t ws42_driver_get_spi_device_config(void) {
  spi_device_interface_config_t devcfg = {
      .clock_speed_hz = CFG_DISPLAY_SPI_FREQ_HZ,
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

  // BUSY pin - INPUT with pull-down: UC8176 BUSY is LOW = busy, HIGH = idle, so a
  // disconnected panel reads busy and wait_busy_ack times out instead of passing.
  pin.intr_type = GPIO_INTR_DISABLE;
  pin.mode = GPIO_MODE_INPUT;
  pin.pull_up_en = DISABLE;
  pin.pull_down_en = ENABLE;
  pin.pin_bit_mask = _BIT(driver_config.gpio_busy_pin);
  gpio_config(&pin);

  gpio_set_level(driver_config.gpio_rst_pin, 1);
  gpio_set_level(driver_config.gpio_dc_pin, 0);
}

static esp_err_t _ws42_driver_exec_init_table(void) {
  for (uint8_t tb_idx = 0; tb_idx < ARRAY_SIZE(_ws42_driver_init_seq); tb_idx++) {
    const ws42_driver_init_table_entry_t entry = _ws42_driver_init_seq[tb_idx];

    ws42_driver_send_command((ws42_driver_cmd_e)entry.cmd);

    for (uint8_t data_idx = 0; data_idx < entry.data_len; data_idx++) {
      ws42_driver_send_data(entry.data[data_idx]);
    }

    if (entry.wait_busy) {
      if (ws42_driver_wait_busy_ack(CFG_DISPLAY_BUSY_TIMEOUT_MS) != ESP_OK) {
        ESP_LOGE(TAG, "Busy timeout after cmd 0x%02X", entry.cmd);
        return ESP_ERR_TIMEOUT;
      }
    }
  }
  return ESP_OK;
}

static void _ws42_driver_spi_send_byte(const uint8_t data, const uint8_t data_command,
                                       bool keep_cs_active) {
  esp_err_t error;
  spi_transaction_t t;
  memset(&t, 0, sizeof(t));

  t.length = BYTE_BITS;
  t.tx_buffer = &data;
  t.user = (void*)(uintptr_t)data_command;
  if (keep_cs_active) {
    t.flags = SPI_TRANS_CS_KEEP_ACTIVE;
  }

  error = spi_device_polling_transmit(screen_spi_handler, &t);
  if (error != ESP_OK) {
    ESP_LOGE(TAG, "SPI transmit error: %d", error);
  }
}

static esp_err_t _ws42_driver_init_spi_device(void) {
  const spi_bus_config_t buscfg = ws42_driver_get_spi_bus_config();
  const spi_device_interface_config_t devcfg =
      ws42_driver_get_spi_device_config();
  spi_device_handle_t spi;
  esp_err_t ret;

  ret = spi_bus_initialize(driver_config.spi_bus, &buscfg, SPI_DMA_CH_AUTO);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "SPI bus init error: %d", ret);
    return ret;
  }

  ret = spi_bus_add_device(driver_config.spi_bus, &devcfg, &spi);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "SPI device add error: %d", ret);
    spi_bus_free(driver_config.spi_bus);
    return ret;
  }

  screen_spi_handler = spi;  // FIX: Only set if successful
  return ESP_OK;
}

uint8_t ws42_driver_init(const ws42_driver_config_t config) {
  driver_config = config;

  _ws42_driver_init_gpio();
  if (_ws42_driver_init_spi_device() != ESP_OK) {
    return ESP_FAIL;
  }
  return ESP_OK;
}

void ws42_driver_hard_reset(void) {
  gpio_set_level(driver_config.gpio_rst_pin, 1);
  sleep_ms(200);
  gpio_set_level(driver_config.gpio_rst_pin, 0);
  sleep_ms(10);
  gpio_set_level(driver_config.gpio_rst_pin, 1);
  sleep_ms(200);
}

esp_err_t ws42_driver_wake(void) {
  ws42_driver_hard_reset();
  return _ws42_driver_exec_init_table();
}

void ws42_driver_begin_bw(void) {
  ws42_driver_send_command(WS42_Driver_CMD_DATA_BW_START);
}

void ws42_driver_begin_red(void) {
  ws42_driver_send_command(WS42_Driver_CMD_DATA_RED_START);
}

esp_err_t ws42_driver_refresh(void) {
  ws42_driver_send_command(WS42_Driver_CMD_DISPLAY_REFRESH);
  sleep_ms(200);  // BUSY needs a moment to assert after 0x12
  esp_err_t err = ws42_driver_wait_busy_ack(CFG_DISPLAY_REFRESH_TIMEOUT_MS);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Refresh did not finish in %d ms", CFG_DISPLAY_REFRESH_TIMEOUT_MS);
  }
  return err;
}

esp_err_t ws42_driver_sleep(void) {
  ws42_driver_send_command(WS42_Driver_CMD_VCOM_SET);
  ws42_driver_send_data(UC8176_VCOM_DATA_INTERVAL_SLEEP);
  ws42_driver_send_command(WS42_Driver_CMD_POWER_OFF);
  esp_err_t err = ws42_driver_wait_busy_ack(CFG_DISPLAY_BUSY_TIMEOUT_MS);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Busy timeout after power off, sleeping anyway");
  }
  ws42_driver_send_command(WS42_Driver_CMD_DEEP_SLEEP);
  ws42_driver_send_data(UC8176_DEEP_SLEEP_CHECK_CODE);
  return err;
}

esp_err_t ws42_driver_wait_busy_ack(uint32_t timeout_ms) {
  uint32_t elapsed = 0;
  const uint32_t tick = 100;

  while (1) {
    ws42_driver_send_command(WS42_Driver_CMD_GET_BUSY);
    if (gpio_get_level(driver_config.gpio_busy_pin)) {
      return ESP_OK;
    }
    if (elapsed >= timeout_ms) {
      ESP_LOGE(TAG, "Display busy timeout exceeded!");
      return ESP_ERR_TIMEOUT;
    }
    sleep_ms(tick);
    elapsed += tick;
  }
}

void ws42_driver_send_command(ws42_driver_cmd_e cmd) {
  _ws42_driver_spi_send_byte((const uint8_t)cmd, 0, false);
}

void ws42_driver_send_data(uint8_t data) {
  _ws42_driver_spi_send_byte(data, 1, false);
}

esp_err_t ws42_driver_send_data_buffer(const uint8_t* data, size_t data_length) {
  if (data_length > CFG_DISPLAY_SPI_MAX_TRANSFER_BYTES) {
    ESP_LOGE(TAG, "SPI buffer too large: %u", (unsigned)data_length);
    return ESP_ERR_INVALID_SIZE;
  }
  spi_transaction_t t;

  memset(&t, 0, sizeof(t));
  t.length = BYTE_BITS * data_length;
  t.tx_buffer = data;
  t.user = (void*)1;
  esp_err_t error = spi_device_polling_transmit(screen_spi_handler, &t);
  if (error != ESP_OK) {
    ESP_LOGE(TAG, "SPI buffer transmit error: %d", error);
  }
  return error;
}

int ws42_driver_stream_sink(void* ctx, const uint8_t* buf, size_t n) {
  (void)ctx;
  return ws42_driver_send_data_buffer(buf, n) == ESP_OK ? 0 : -1;
}

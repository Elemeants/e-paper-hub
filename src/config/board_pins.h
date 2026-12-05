/**
 * @file board_pins.h
 * @brief Board wiring: GPIO numbers and SPI host selection for the ESP32 DevKit + Waveshare 4.2" board.
 *
 * ESP-ONLY (includes driver/spi_master.h): include it from main.c / board code only, never from
 * host-tested modules. GPIO numbers are plain ints, converted to gpio_num_t at the use site.
 * Hosts use the IDF enum symbols (SPI2_HOST = 1, SPI3_HOST = 2), not raw ints.
 */
#pragma once

#include <driver/spi_master.h>

/** E-paper panel (UC8176) on SPI2_HOST. */
#ifndef CFG_BUS_EPD_HOST
#define CFG_BUS_EPD_HOST SPI2_HOST
#endif
#define CFG_PIN_EPD_CLK 19
#define CFG_PIN_EPD_MOSI 23
#define CFG_PIN_EPD_MISO -1 /* not connected: GPIO25 is BUSY only */
#define CFG_PIN_EPD_CS 22
#define CFG_PIN_EPD_BUSY 25
#define CFG_PIN_EPD_RST 26
#define CFG_PIN_EPD_DC 27

/** microSD over SPI3_HOST. */
#ifndef CFG_BUS_SD_HOST
#define CFG_BUS_SD_HOST SPI3_HOST
#endif
#define CFG_PIN_SD_CLK 5
#define CFG_PIN_SD_MOSI 17
#define CFG_PIN_SD_MISO 16
#define CFG_PIN_SD_CS 18

/** MAX17048 fuel gauge on I2C0. */
#define CFG_PIN_I2C_SDA 14
#define CFG_PIN_I2C_SCL 13

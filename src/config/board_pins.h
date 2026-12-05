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
#ifndef CFG_PIN_EPD_CLK
#define CFG_PIN_EPD_CLK 19
#endif
#ifndef CFG_PIN_EPD_MOSI
#define CFG_PIN_EPD_MOSI 23
#endif
#ifndef CFG_PIN_EPD_MISO
#define CFG_PIN_EPD_MISO -1 /* not connected: GPIO25 is BUSY only */
#endif
#ifndef CFG_PIN_EPD_CS
#define CFG_PIN_EPD_CS 22
#endif
#ifndef CFG_PIN_EPD_BUSY
#define CFG_PIN_EPD_BUSY 25
#endif
#ifndef CFG_PIN_EPD_RST
#define CFG_PIN_EPD_RST 26
#endif
#ifndef CFG_PIN_EPD_DC
#define CFG_PIN_EPD_DC 27
#endif

/** microSD over SPI3_HOST. */
#ifndef CFG_BUS_SD_HOST
#define CFG_BUS_SD_HOST SPI3_HOST
#endif
#ifndef CFG_PIN_SD_CLK
#define CFG_PIN_SD_CLK 5
#endif
#ifndef CFG_PIN_SD_MOSI
#define CFG_PIN_SD_MOSI 17
#endif
#ifndef CFG_PIN_SD_MISO
#define CFG_PIN_SD_MISO 16
#endif
#ifndef CFG_PIN_SD_CS
#define CFG_PIN_SD_CS 18
#endif

/** MAX17048 fuel gauge on I2C0. */
#ifndef CFG_PIN_I2C_SDA
#define CFG_PIN_I2C_SDA 14
#endif
#ifndef CFG_PIN_I2C_SCL
#define CFG_PIN_I2C_SCL 13
#endif

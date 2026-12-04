# CLAUDE.md

## Purpose
InkPortrait ("E-Paper Portrait Hub"): ESP-IDF firmware (built via PlatformIO) that shows raw 1bpp
`.bin` images from a microSD card on a Waveshare 4.2" e-paper panel, one every ~10 s, and reads
battery % from a MAX17048 gauge. Roadmap: Wi-Fi image receive, dithering.

## Hardware
- ESP32 DevKit (`esp32doit-devkit-v1`, 2 MB flash per sdkconfig, 160 MHz, **no PSRAM**).
- Waveshare 4.2" 400x300 B/W/R panel, UC8176 controller, "old" API, SPI2_HOST (CLK19 MOSI23 CS22 DC27 RST26 BUSY25; MISO also set to 25 - conflict).
- microSD over SPI3_HOST (CLK5 MOSI17 MISO16 CS18), FAT mounted at `/sdcard`.
- MAX17048 on I2C0 (SDA14 SCL13, addr 0x36). Pins are all set in `src/main.c`.

## Commands
- Build: `~/.platformio/penv/bin/pio run` (env `esp32doit-devkit-v1`; ~1-5 min, first run installs toolchain)
- Flash: `pio run -t upload`   Monitor: `pio device monitor -b 115200`   Clean: `pio run -t clean`
- `platformio.ini` runs `utils/git_rev.py` for `FIRMWARE_VERSION` (git describe --tags + sha + `-d` if dirty; "UNKNOWN" if no tag).
- No unit tests (`test/` empty). CI: `.github/workflows/builds.yml` runs `pio run` on main.

## Directory map
- `src/main.c` pin config + `app_main` loop. `src/hub.{c,h}` orchestration, SD scan, image list, render step.
- `src/screen/frame.{c,h}` 8-bit-per-pixel frame buffer + primitives. `src/screen/renderer.{c,h}` frame -> panel planes -> SPI.
- `src/drivers/display|sdcard|battery/` hardware drivers. `src/fonts/` ST 11x16 font. `src/test_image.*` embedded sample (unused).
- `src/utils/` `defs.h` (bit macros), `timing.h` (`sleep_ms`, `_KHZ`, `_MHZ`).
- `notes/` hardware notes + `architecture-investigation.md` (memory analysis, refactor plan).
- Root `CMakeLists.txt` + `src/CMakeLists.txt` (GLOBs all of `src/*.*`). `sdkconfig.*` are tracked.

## Architecture / data flow
`app_main` -> `hub_initialize` (drivers: battery, display, SD; attach frame buffer; scan `/sdcard` for `*.bin`/`*.BIN`
into a malloc'd linked list) -> loop `hub_render_next_image` + 10 s delay.
Render: fopen file -> `__file_bitmap_buffer` (15000 B, 1bpp) -> `graphics_frame_buffer_draw_bitmap` (inverted, at y=21)
expands per pixel into `__frame_buffer` (400*300 = 120000 B, 1 byte/pixel: 0=BLACK 1=WHITE 2=RED) ->
`graphics_renderer_update` packs black plane (mask 0x01) and red plane (mask 0x02) into `renderer_buffer` (15000 B)
-> SPI: cmd 0x10 + plane, cmd 0x13 + plane, 0x12 refresh. Details: `notes/architecture-investigation.md`.
Image format: 400x300, 1bpp, MSB first, 15000 B; bit 1 = white, bit 0 = black.

## Memory budget (ESP32, ~320 KB heap max, no PSRAM)
| Buffer | Bytes | Where |
|---|---|---|
| `__frame_buffer` (hub.c) | 120000 | static .bss |
| `__file_bitmap_buffer` (hub.c) | 15000 | static .bss |
| `renderer_buffer` (renderer.c) | 15000 | static .bss |
| `white_data` in `ws42_driver_ops_clear_screen` | 75000 | **stack** (main stack is 3584 B) |
| `full_path` (hub.c) | 1024 | static |
| SPI DMA bus limits | 16384 (panel), 4096 (SD) | DMA descriptors |
Static total 151 KB: near/over ESP32 static DRAM limit; target is <= 30 KB for the whole render path.

## Conventions
- C (gnu), 2-space indent, `snake_case`; public API `module_verb_noun` (`ws42_driver_*`, `graphics_frame_buffer_*`, `hub_*`); private helpers `_underscore_prefix`.
- Doxygen `@file/@author/@brief` headers; `/** Private variables */` / `/** Public functions */` section markers; `static const char* TAG`.
- Drivers take a `*_config_t` struct and return `uint8_t` status (`ESP_OK`/`ESP_FAIL`); `// FIX:` comments mark prior bug fixes.
- Timing via `sleep_ms()` (vTaskDelay at FREERTOS_HZ=100, so 10 ms granularity).

## Gotchas
- Repo is on `/mnt/f` (WSL): working tree files are often CRLF while HEAD is LF. Many files show as modified by line endings only. Normalize to LF (`sed -i 's/\r$//'`) before committing; do not add .gitattributes.
- Build currently FAILS on the WIP baseline (see investigation notes): `ESP_LOGE/TAG` missing in the display driver, duplicate `ws42_partial_refresh_config_t` typedef in .c and .h, `bool` undeclared in renderer.h.
- `clear_screen` puts 75000 B on a 3584 B stack and passes the length as `uint16_t` (truncates to 9464); SPI max transfer is 16384.
- `wait_busy_ack` times out at 1 s but a tri-color refresh takes ~4 s.
- `hub_render_next_image` frees each node after showing it: images play once, then "no image found" forever.
- BUSY and MISO are both GPIO25. Git identity is not configured globally; use `git -c user.name=... -c user.email=...`.
- Never push or switch branches without being asked; work branch is `task/claude-refactor`.

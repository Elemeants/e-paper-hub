# CLAUDE.md

## Purpose
InkPortrait ("E-Paper Portrait Hub"): ESP-IDF firmware (built via PlatformIO) that shows raw 1bpp
`.bin` images from a microSD card on a Waveshare 4.2" e-paper panel, one every ~10 s, and reads
battery % from a MAX17048 gauge. Roadmap: Wi-Fi image receive, dithering.

## Hardware
- ESP32 DevKit (`esp32doit-devkit-v1`, 2 MB flash per sdkconfig, 160 MHz, **no PSRAM**).
- Waveshare 4.2" 400x300 B/W/R panel, UC8176 controller, "old" API, SPI2_HOST (CLK19 MOSI23 CS22 DC27 RST26 BUSY25; MISO unused: `spi_miso_pin = -1` in `src/main.c`, GPIO25 is BUSY only).
- microSD over SPI3_HOST (CLK5 MOSI17 MISO16 CS18), FAT mounted at `/sdcard`.
- MAX17048 on I2C0 (SDA14 SCL13, addr 0x36). Pins are all set in `src/main.c`.

## Commands
- Build: `~/.platformio/penv/bin/pio run` (env `esp32doit-devkit-v1`; ~1-5 min, first run installs toolchain)
- Flash: `pio run -t upload`   Monitor: `pio device monitor -b 115200`   Clean: `pio run -t clean`
- `platformio.ini` runs `utils/git_rev.py` for `FIRMWARE_VERSION` (git describe --tags + sha + `-d` if dirty; "UNKNOWN" if no tag).
- Host tests (pure C, no ESP-IDF): `make -C test/host test` (gcc, `-Wall -Wextra -Werror`) covers `src/epd/epd_stream.c` and `src/screen/frame.c`. Host tests must live outside `src/` because `src/CMakeLists.txt` uses `GLOB_RECURSE` over `src/`. No pio native env. CI: `.github/workflows/builds.yml` runs `pio run` on main.

## Directory map
- `src/main.c` pin config + `app_main` loop. `src/hub.{c,h}` orchestration, SD scan, image list, render step.
- `src/epd/epd_stream.{c,h}` pure-C chunked plane streaming (callbacks, no ESP headers). `src/screen/frame.{c,h}` packed 1bpp band drawing primitives (ESP-free). `src/screen/renderer.{c,h}` UI path: `graphics_renderer_render(draw_cb, ctx)` draws 20-row bands into one DMA chunk and streams them.
- `src/drivers/display|sdcard|battery/` hardware drivers. `src/fonts/` ST 11x16 font.
- `src/utils/` `defs.h` (bit macros), `timing.h` (`sleep_ms`, `_KHZ`, `_MHZ`).
- `notes/` hardware notes + `architecture-investigation.md` (memory analysis, refactor plan).
- Root `CMakeLists.txt` + `src/CMakeLists.txt` (GLOBs all of `src/*.*`). `sdkconfig.*` are tracked.

## Architecture / data flow
`app_main` -> `hub_initialize` (drivers: battery, display GPIO+SPI only, SD; scan `/sdcard` for `*.bin`/`*.BIN` into a
malloc'd linked list that is never freed) -> if screen and SD are OK, loop `hub_render_next_image` + 10 s delay
(a static cursor walks the list and wraps to the head).
Render (SD image): fopen "rb" -> `heap_caps_malloc(EPD_CHUNK_BYTES=1000, MALLOC_CAP_DMA)` -> `ws42_driver_wake()` (hard reset, 0x06 booster
{17,17,17}, 0x04 + wait, 0x00 {0x0F}) -> `0x10` + `epd_stream_bw_plane` (21 rows of 0xFF, then the file in 1000 B chunks,
short reads/EOF padded 0xFF; always exactly 15000 B; `epd_read_fn` returns `ssize_t`, negative = read error (hub checks `ferror()`) which aborts the stream, skips 0x13 and the refresh, but still sleeps the panel) -> `0x13` + `epd_stream_fill(EPD_RED_NONE)` -> `0x12` refresh, wait up to 30 s
(full B/W/R refresh takes about 15 s) -> sleep (`0x50 {0xF7}`, `0x02`, wait, `0x07 {0xA5}`) -> free chunk, fclose.
The old `clear_screen` step is gone (it was useless: the following 0x10 write overwrites the panel RAM anyway).
UI path: `graphics_renderer_render` runs the same protocol but fills each 20-row band via the draw callback (once per plane).
Image format: 400x300, 1bpp, MSB first, 15000 B; bit 1 = white, bit 0 = black. SD images are shifted down 21 rows, so only 13950 B (279 rows) of the file are read and the last 21 rows are clipped. Details: `notes/architecture-investigation.md`.

## Memory budget (ESP32, ~320 KB heap max, no PSRAM)
Measured with `pio run`: RAM 166324 B (50.8%) before the refactor (build-fixed baseline) -> 15564 B (4.7%) after; flash 302105 -> 302685 B.
| Buffer | Bytes | Where |
|---|---|---|
| DMA chunk (hub render / renderer) | 1000 | heap, allocated per render, freed after |
| `full_path` (hub.c) | 280 | static |
| Image list nodes | ~8 + path each | heap, kept for the program lifetime |
| SPI DMA bus limits | 1000 (panel `max_transfer_sz`), 4096 (SD) | DMA descriptors |
Removed: `__frame_buffer` 120000, `__file_bitmap_buffer` 15000, `renderer_buffer` 15000, 75000 B stack `white_data`.

## Conventions
- C (gnu), 2-space indent, `snake_case`; public API `module_verb_noun` (`ws42_driver_*`, `graphics_frame_buffer_*`, `hub_*`); private helpers `_underscore_prefix`.
- Doxygen `@file/@author/@brief` headers; `/** Private variables */` / `/** Public functions */` section markers; `static const char* TAG`.
- Drivers take a `*_config_t` struct and return `uint8_t` status (`ESP_OK`/`ESP_FAIL`); `// FIX:` comments mark prior bug fixes.
- Timing via `sleep_ms()` (vTaskDelay at FREERTOS_HZ=100, so 10 ms granularity).

## Gotchas
- Repo is on `/mnt/f` (WSL): working tree files are often CRLF while HEAD is LF. Many files show as modified by line endings only. Normalize to LF (`sed -i 's/\r$//'`) before committing; do not add .gitattributes.
- **Hardware verification needed: red polarity.** In the Waveshare epd4in2b V1 (UC8176/IL0398) reference code, 0xFF in plane 0x13 means no red and a 0 bit means red, so an all-zero red plane gives an all-red screen. The code sends 0xFF (`EPD_RED_NONE`, the single switch in `src/epd/epd_stream.h`). Confirm on the real panel; if the screen shows all red/ghosting, flip `EPD_RED_NONE`.
- A B/W/R full refresh takes about 15 s; busy timeouts must be 20-30 s (refresh uses 30 s, other waits 2 s).
- **Hardware verification needed: BUSY pull-down.** The BUSY input (GPIO25) uses a pull-down (UC8176: low = busy, high = idle) so a disconnected panel reads busy and busy waits return `ESP_ERR_TIMEOUT` rather than passing. Confirm a real panel still drives BUSY high when idle (no external pull-down fighting it).
- `ws42_driver_send_data_buffer` rejects lengths over `EPD_CHUNK_BYTES` (bus `max_transfer_sz`); a stream chunk must be a multiple of one 50 B row.
- `src/CMakeLists.txt` GLOBs everything under `src/`: never put host tests or `main()` files there.
- Git identity is not configured globally; use `git -c user.name=... -c user.email=...`.
- Never push or switch branches without being asked; work branch is `task/claude-refactor`.

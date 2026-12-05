# CLAUDE.md

## Purpose
InkPortrait ("E-Paper Portrait Hub"): ESP-IDF firmware (built via PlatformIO) that shows raw 1bpp
`.bin` images from a microSD card on a Waveshare 4.2" e-paper panel, one every ~10 s, and reads
battery % from a MAX17048 gauge. Roadmap: Wi-Fi image receive, dithering.

## Hardware
- ESP32 DevKit (`esp32doit-devkit-v1`, 2 MB flash per sdkconfig, 160 MHz, **no PSRAM**).
- Waveshare 4.2" 400x300 B/W/R panel, UC8176 controller, "old" API, SPI2_HOST (CLK19 MOSI23 CS22 DC27 RST26 BUSY25; MISO unused: `CFG_PIN_EPD_MISO -1` in `src/config/board_pins.h`, GPIO25 is BUSY only).
- BLE: ESP32 internal radio, NimBLE peripheral (no GPIOs).
- microSD over SPI3_HOST (CLK5 MOSI17 MISO16 CS18), FAT mounted at `/sdcard`.
- MAX17048 on I2C0 (SDA14 SCL13, addr 0x36). Pin numbers live in `src/config/board_pins.h`; `src/main.c` builds the config structs from them.

## Commands
- `sdkconfig.defaults` holds the hand-written BLE/partition/CPU/FreeRTOS delta; it only applies if `sdkconfig.esp32doit-devkit-v1` lacks the option, so delete that file before regenerating (`rm sdkconfig.esp32doit-devkit-v1 && pio run`). `platformio.ini` sets `board_build.partitions = partitions_singleapp_large.csv` (1.5 MB app slot, flash stays 2 MB).
- Build: `~/.platformio/penv/bin/pio run` (env `esp32doit-devkit-v1`; ~1-5 min, first run installs toolchain)
- Flash: `pio run -t upload`   Monitor: `pio device monitor -b 115200`   Clean: `pio run -t clean`
- `platformio.ini` runs `utils/git_rev.py` for `FIRMWARE_VERSION` (git describe --tags + sha + `-d` if dirty; "UNKNOWN" if no tag).
- Host tests (pure C, no ESP-IDF): `make -C test/host test` (gcc, `-Wall -Wextra -Werror`) covers `src/epd/epd_stream.c`, `src/screen/frame.c`, `src/storage/image_name.c` the config static asserts (`test_config.c`), `src/ble/ble_payload.c`, `src/utils/utf8.c` and `src/status/device_status.c` (FreeRTOS stubbed in `test/host/stubs/`). `make -C test/host test` also runs `test-overrides` (all tests rebuilt with a 296x128 geometry) and `test-static-asserts` (each invalid override must FAIL to compile). To check an alternate geometry, pass overrides, e.g. `CFLAGS` with `-DCFG_DISPLAY_W=296 -DCFG_DISPLAY_H=128 -DCFG_RENDER_CHUNK_BYTES=592 -DCFG_DISPLAY_SPI_MAX_TRANSFER_BYTES=592` to gcc. Host tests must live outside `src/` because `src/CMakeLists.txt` uses `GLOB_RECURSE` over `src/`. No pio native env. CI: `.github/workflows/builds.yml` runs `pio run` on main.

## Directory map
- `src/config/` all build-time constants, one header per feature: `display_config.h`, `render_config.h`, `storage_config.h`, `battery_config.h`, `app_config.h` (also the main loop slice and battery poll period), `ble_config.h` and `status_config.h` (BLE and status layer constants, `CFG_BLE_*` / `CFG_STATUS_*`) (ESP-free, `config.h` umbrella) and `board_pins.h` (GPIO numbers + SPI hosts, ESP-only: include from `main.c` only). `src/main.c` builds peripheral config structs from them + `app_main` loop. `src/hub.{c,h}` orchestration, SD scan, image list, render step.
- `src/storage/image_name.{c,h}` pure-C image name predicate. `src/epd/epd_stream.{c,h}` pure-C chunked plane streaming (callbacks, no ESP headers). `src/screen/frame.{c,h}` packed 1bpp band drawing primitives (ESP-free). `src/screen/renderer.{c,h}` UI path: `graphics_renderer_render(draw_cb, ctx)` draws 20-row bands into one DMA chunk and streams them.
- `src/ble/` BLE status feature: `ble_payload.{c,h}` (pure-C encoders, host-tested), `ble_service.{c,h}` (NimBLE: GATT, Just Works bonding, advertising, rate-limited notify). `src/status/` `device_status_types.h` (pure-C snapshot type) and `device_status.{c,h}` (mutex-guarded snapshot + change callback; no BLE dependency). `src/utils/utf8.{c,h}` pure-C UTF-8 prefix helper. Spec: `notes/ble-status-spec.md`.
- `src/drivers/display|sdcard|battery/` hardware drivers. `src/fonts/` ST 11x16 font.
- `src/utils/` `defs.h` (bit macros), `timing.h` (`sleep_ms`, `_KHZ`, `_MHZ`).
- `notes/` hardware notes + `architecture-investigation.md` (memory analysis, refactor plan).
- Root `CMakeLists.txt` + `src/CMakeLists.txt` (GLOBs all of `src/*.*`). `sdkconfig.*` are tracked.

## Architecture / data flow
`app_main` -> `device_status_init` -> `hub_initialize` (drivers: battery, display GPIO+SPI only, SD; scan `/sdcard` for names whose last extension matches `CFG_STORAGE_IMAGE_EXT` (case-insensitive `strcasecmp`, `storage_is_image_name` in `src/storage/image_name.c`) into a
malloc'd linked list that is never freed) -> `device_status_set_hw` -> battery poll -> `ble_service_start` (failure is logged, never stops the loop) -> if screen and SD are OK, loop `hub_render_next_image` + battery poll + `CFG_APP_IMAGE_PERIOD_MS` delay in `CFG_APP_MAIN_SLICE_MS` slices (a static cursor walks the list and wraps to the head); otherwise a poll-only loop keeps BLE diagnosable. The battery is polled only from the main task (`max17048_i2c_driver_read_percent`, non-aborting) every `CFG_APP_BATT_POLL_PERIOD_MS` and after each render; BLE reads only the `device_status` snapshot. `hub_render_next_image` publishes image index/count/name/state atomically via `device_status_set_image`.
Render (SD image): fopen "rb" -> `heap_caps_malloc(CFG_RENDER_CHUNK_BYTES=1000, MALLOC_CAP_DMA)` -> `ws42_driver_wake()` (hard reset, 0x06 booster
{17,17,17}, 0x04 + wait, 0x00 {0x0F}) -> `0x10` + `epd_stream_bw_plane` (21 rows of 0xFF, then the file in 1000 B chunks,
short reads/EOF padded 0xFF; always exactly 15000 B; `epd_read_fn` returns `ssize_t`, negative = read error (hub checks `ferror()`) which aborts the stream, skips 0x13 and the refresh, but still sleeps the panel) -> `0x13` + `epd_stream_fill(CFG_DISPLAY_RED_NONE_BYTE)` -> `0x12` refresh, wait up to 30 s
(full B/W/R refresh takes about 15 s) -> sleep (`0x50 {0xF7}`, `0x02`, wait, `0x07 {0xA5}`) -> free chunk, fclose.
The old `clear_screen` step is gone (it was useless: the following 0x10 write overwrites the panel RAM anyway).
UI path: `graphics_renderer_render` runs the same protocol but fills each 20-row band via the draw callback (once per plane).
Image format: 400x300, 1bpp, MSB first, 15000 B; bit 1 = white, bit 0 = black. SD images are shifted down `CFG_RENDER_IMAGE_Y_OFFSET`=21 rows, so only `CFG_RENDER_IMAGE_READ_BYTES`=13950 B (279 rows) of the file are read and the last 21 rows are clipped. Details: `notes/architecture-investigation.md`.

## Memory budget (ESP32, ~320 KB heap max, no PSRAM)
Measured with `pio run`: RAM 166324 B (50.8%) before the refactor (build-fixed baseline) -> 15564 B (4.7%) after; flash 302105 -> 302685 B. After config centralization: RAM 15620 B (4.8%), flash 303329 B (config struct fields).
| Buffer | Bytes | Where |
|---|---|---|
| DMA chunk (hub render / renderer) | 1000 | heap, allocated per render, freed after |
| `full_path` (hub.c, `CFG_STORAGE_PATH_MAX`) | 280 | static |
| Image list nodes | ~8 + path each | heap, kept for the program lifetime |
| SPI DMA bus limits | 1000 (panel `max_transfer_sz`), 4096 (SD) | DMA descriptors |
BLE (NimBLE, measured with `pio run`): RAM 15564 B (4.7%) -> 29140 B (8.9%); flash 303161 B -> 650781 B (42.4% of the 1.5 MB `single_app_large` slot). Runtime heap use is logged at boot and after encryption (`ble: heap ...`); measure on hardware.
Removed: `__frame_buffer` 120000, `__file_bitmap_buffer` 15000, `renderer_buffer` 15000, 75000 B stack `white_data`.

## Conventions
- C (gnu), 2-space indent, `snake_case`; public API `module_verb_noun` (`ws42_driver_*`, `graphics_frame_buffer_*`, `hub_*`); private helpers `_underscore_prefix`.
- New constants go in `src/config/<feature>_config.h` as `CFG_<FEATURE>_<NAME>` (units as suffix: `_MS`, `_HZ`, `_BYTES`, `_ROWS`), each tunable wrapped in `#ifndef`/`#endif` so `build_flags = -DCFG_...=` in `platformio.ini` overrides it; derived values are computed (not guarded) and invariants are `_Static_assert`s. Drivers do not include `config.h`: board wiring/generic tunables arrive via their `*_config_t` (filled in `main.c`); only the display driver includes `display_config.h` (panel-specific). Protocol bytes/registers/opcodes, SPI mode and TAGs stay private in the driver.
- Doxygen `@file/@author/@brief` headers; `/** Private variables */` / `/** Public functions */` section markers; `static const char* TAG`.
- Drivers take a `*_config_t` struct and return `uint8_t` status (`ESP_OK`/`ESP_FAIL`); `// FIX:` comments mark prior bug fixes.
- Timing via `sleep_ms()` (vTaskDelay at FREERTOS_HZ=100, so 10 ms granularity).

## Gotchas
- Repo is on `/mnt/f` (WSL): working tree files are often CRLF while HEAD is LF. Many files show as modified by line endings only. Normalize to LF (`sed -i 's/\r$//'`) before committing; do not add .gitattributes.
- **Hardware verification needed: red polarity.** In the Waveshare epd4in2b V1 (UC8176/IL0398) reference code, 0xFF in plane 0x13 means no red and a 0 bit means red, so an all-zero red plane gives an all-red screen. The code sends 0xFF (`CFG_DISPLAY_RED_NONE_BYTE`, the single switch in `src/config/display_config.h`). Confirm on the real panel; if the screen shows all red/ghosting, flip it.
- A B/W/R full refresh takes about 15 s; busy timeouts must be 20-30 s (refresh uses 30 s, other waits 2 s).
- **Hardware verification needed: BUSY pull-down.** The BUSY input (GPIO25) uses a pull-down (UC8176: low = busy, high = idle) so a disconnected panel reads busy and busy waits return `ESP_ERR_TIMEOUT` rather than passing. Confirm a real panel still drives BUSY high when idle (no external pull-down fighting it).
- `ws42_driver_send_data_buffer` rejects lengths over `CFG_DISPLAY_SPI_MAX_TRANSFER_BYTES` (bus `max_transfer_sz`); a stream chunk (`CFG_RENDER_CHUNK_BYTES`) must be a multiple of one 50 B row (`CFG_DISPLAY_ROW_BYTES`). Static asserts in `src/config/*.h` enforce this at compile time.
- `src/CMakeLists.txt` GLOBs everything under `src/`: never put host tests or `main()` files there. `GLOB_RECURSE` has no `CONFIGURE_DEPENDS` (not allowed in the component-requirements script mode, tried and reverted): after adding a new `.c` under `src/`, run `pio run -t clean` (or touch `src/CMakeLists.txt`) so CMake re-globs. New headers need nothing.
- Git identity is not configured globally; use `git -c user.name=... -c user.email=...`.
- Never push or switch branches without being asked; work branch is `task/claude-refactor`.

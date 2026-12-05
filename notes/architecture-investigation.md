# Architecture investigation

Baseline: commit "WIP baseline: user's in-progress display/renderer changes" (5e5e901) on `task/claude-refactor`.

## 1. Build status of the baseline
`pio run` FAILS (57 s, no RAM/flash summary produced). Errors:
- `src/screen/renderer.h:53` unknown type `bool` (missing `<stdbool.h>`).
- `waveshare_42in_spi_driver.c`: `ESP_LOGE`/`TAG` undeclared (no `esp_log.h`, no TAG); `ws42_partial_refresh_config_t`
  and the `ws42_driver_partial_refresh` prototype are defined in both .h and .c (conflicting types).
- Warnings: `sizeof(white_data)` (75000) narrowed to `uint16_t` = 9464 (`-Woverflow`); unused `cmds`, unused `_ws42_driver_send_reset`, unused `TAG` in frame.c.
Even after fixing, expect link risk: 151 KB of static .bss (see below) vs ESP32 static DRAM window (~124-160 KB with IDF
overhead). This is an estimate, not yet measured.

## 2. Boot / control flow
`app_main` (main.c) -> `hub_initialize(config)`: memset hub struct, copy config -> `_driver_inits` (MAX17048 init; display init:
GPIO, SPI2 bus+device @26 MHz mode 0, hard reset, 0x04 power on, 0x00 panel setting 0x0F; SD init: SPI3 bus (max_transfer 4096),
`esp_vfs_fat_sdspi_mount` @20 MHz, max_files 5) -> `_configure_frame_renderer` (clear frame buffer to WHITE, attach to renderer)
-> `_configure_image_loop` (opendir `/sdcard`, regular files whose extension matches `CFG_STORAGE_IMAGE_EXT` case-insensitively (`strcasecmp`) -> malloc'd `ImageNode` list).
Loop: `hub_render_next_image()` then `sleep_ms(10000)`. Each call fopen, `fread` 15000 B, clear, draw bitmap at (0,21), `graphics_renderer_update()`,
then frees the node (list is consumed; after the last image the hub logs "no image found" forever - the "circular" fix does not work
because `e_paper_hub_dev.images` becomes NULL). `main.c` also prints battery % once. If the SD/screen init fails, `_driver_inits` returns
but hub continues anyway.

## 3. Pixel formats
- Frame buffer: 1 byte per pixel, values `GRAPHICS_COLOR_BLACK=0, WHITE=1, RED=2` (only 2 bits used) => 120000 B.
- Panel (UC8176, panel setting 0x0F, B/W/R): two 1bpp planes, 15000 B each (`(400/8)*300`). Data (R,BW): 00 black, 01 white, 10/11 red.
  So BW plane bit=1 means white. **Red polarity correction:** in the Waveshare epd4in2b V1 (UC8176/IL0398) reference code, 0xFF in plane 0x13 means no red and bit 0 means red; an all-zero red plane therefore gives an all-red screen. The refactor sends 0xFF (`CFG_DISPLAY_RED_NONE_BYTE`). Hardware verification needed: red polarity. No 2-bit grayscale is used (the panel is not a grayscale part).
- SD image file: 1bpp 15000 B, MSB first, bit 1 = white. `draw_bitmap` inverts the byte and paints BLACK where the file bit is 0.
  Placed at y=21, so the last 21 rows of the 300-row file are clipped. Red plane is always all-zero for SD images.
- Font: ST 11x16 (`font_16`), stored 2 bytes/row, 95 chars ~3 KB in flash (const). `test_image` (400x280, ~14 KB) is const flash and unused.

## 4. Buffer inventory
| Buffer | Size | Kind / owner | Lifetime | Notes |
|---|---|---|---|---|
| `__frame_buffer` | 120000 B | static .bss, hub.c; pointer shared via `frame_buffer` struct (copied by value into `e_paper_hub_dev`, no pixel copy) | forever | 8x bloat vs 1bpp black plane |
| `__file_bitmap_buffer` | 15000 B | static, hub.c | forever | raw SD read, immediately expanded into frame buffer |
| `renderer_buffer` | 15000 B | static, renderer.c | forever | reused for black plane then red plane; DRAM so DMA-capable |
| `white_data[75000]` | 75000 B | **stack** in `ws42_driver_ops_clear_screen` | per update | main task stack is 3584 B => overflow; also 5x the 15000 B plane; length truncated to 9464 by uint16 and > 16384 SPI limit |
| `partial_black/red_buffer` VLAs | `(w+7)/8*h` each | stack, `update_partial` | per call | real bugs: 2x15000 B on a 3584 B stack plus `uint16_t` length casts (not uninitialized data) |
| `full_path[1024]` | 1024 B | static, hub.c | forever | |
| `ImageNode` + path | ~8 + len B each | heap | until shown | |
| Panel SPI bus DMA | `max_transfer_sz` 16384, DMA descriptors | IDF | forever | 15000 B plane fits in one transfer; 75000 does not |
| SD SPI bus | 4096 | IDF | forever | FATFS sector buffers (512 B each x open files) on heap |
Static total: 151,024 B (.bss) + 75,000 B transient stack. Peak data copies of one image: file(15000) -> fb(120000) -> plane(15000) x2.
Redundancy: the same 15000 bits exist as file buffer, an expanded 8bpp frame, and a re-packed plane; the red plane is pure zeros.

## 5. Rendering sequence (board <-> panel), as coded
Init (`ws42_driver_init`): GPIO config (RST out, DC out, BUSY in pull-up) -> `spi_bus_initialize` + `spi_bus_add_device` (26 MHz, CS hardware,
DC toggled in `pre_cb`, polling transmits) -> hard reset (RST high 200 ms, low 10 ms, high 200 ms, wait busy) -> sleep 1 s ->
`0x04` POWER ON, wait busy -> `0x00` PANEL SETTING data `0x0F`, wait busy. LUT comes from OTP (REG_EN=0); no 0x01/0x06/0x50/0x61 sent.
Per image (`graphics_renderer_update`):
1. `ws42_driver_ops_clear_screen`: `0x02` POWER OFF, wait busy.
2. `0x10` DATA_BW_START, wait busy; send `white_data` (intended 0xFF fill); wait busy.
3. `0x11` DATA STOP, wait busy; `0x04` POWER ON, wait busy.
4. Pack frame -> black plane (pixel & 0x01) into `renderer_buffer`; `0x10` then 15000 B over SPI.
5. Pack frame -> red plane (pixel & 0x02); `0x13` then 15000 B.
6. `0x12` DISPLAY REFRESH; sleep 200 ms; `wait_busy_ack`; sleep 2000 ms.
`wait_busy_ack`: sends `0x71` GET_STATUS, sleeps 20 ms, loops until BUSY pin reads high, max 1 s total (a 4.2" B/W/R full refresh takes about 15 s, not ~4 s, so it times out; timeout must be 20-30 s), +20 ms.
Also missing from init: `0x06` BOOSTER_SOFT_START {0x17,0x17,0x17}. Reference sleep sequence: `0x50 {0xF7}`, `0x02`, wait busy, `0x07 {0xA5}`.
Bug: `_ws42_driver_send_reset` sent 0x12, which is DISPLAY_REFRESH, not a soft reset.
Never sent: `0x07` DEEP SLEEP (panel stays powered after refresh - bad for battery/image retention), `0x50` VCOM/data interval, LUT writes.
Partial refresh (`0x90/0x91/0x92`) exists but is incomplete (width/height are uint8_t, 0x91/0x92 misused, `update_partial` does not call it).
SPI per-byte commands use `spi_device_polling_transmit` (CPU busy-wait); 15000 B at 26 MHz takes ~5 ms.

## 6. Ranked memory-refactor proposals
Constraint: ESP32 DevKit has no PSRAM; ~320 KB SRAM, static .bss limited, heap blocks fragment; DMA needs internal DRAM.
1. **Stream SD -> panel in chunks, no frame buffer for image playback.** Read a chunk (only needs to be a multiple of one 50 B row) from the file into one small
   `heap_caps_malloc(MALLOC_CAP_DMA)` chunk (e.g. 1000 B = 20 rows) and send straight after `0x10`; the file layout already equals the BW plane
   (bit1=white). Send zeros in chunks after `0x13` (red plane). Handle the 21-row offset by sending white (0xFF) rows first and skipping.
   Saves ~149 KB (151,024 -> ~1 KB), removes the 75 KB stack bomb. Risk: low-medium; frame/renderer text/shape drawing bypassed (keep it for UI).
2. **Fix `clear_screen`**: stream a 0xFF chunk repeatedly (or skip it; the new 0x10 data overwrites the panel). Chunk 1-2 KB. Saves 75,000 B stack
   (fixes certain overflow). Risk: very low. Do this first regardless.
3. **1bpp-per-plane frame buffer** for UI drawing (`graphics_frame_buffer_t` packed: BW 15000 B + optional red 15000 B, or 2bpp = 30000 B).
   `draw_pixel` does bit math; renderer sends planes directly with no pack step (also deletes `renderer_buffer`). Saves 120000 -> 15000/30000
   (90-105 KB) plus 15000 B renderer buffer. Risk: medium (rewrite of frame.c, text/bitmap code, clear semantics).
4. **Band/stripe rendering**: frame buffer holds N rows (e.g. 30 rows = 1.5 KB 1bpp) and the app re-draws per band via callback while the
   renderer sends each band. Saves ~14 KB vs full 1bpp plane; valuable only if full-screen UI drawing is needed. Risk: medium-high (draw API takes band origin).
5. **Single shared transfer buffer**: keep one `renderer_buffer`/DMA chunk used by SD read and SPI send (merge `__file_bitmap_buffer`, `renderer_buffer`).
   Saves 15,000 B if 1 not adopted. Risk: low.
6. **Allocate on demand from heap instead of static .bss** (malloc before render, free after, since refresh is every 10 s+): removes the static DRAM
   link limit and returns RAM when idle. Saves 0 peak, but avoids linker overflow and fragmentation if combined with 3. Risk: low (check NULL).
7. **Shrink SPI bus config**: `max_transfer_sz` 16384 -> 2048 once chunked (saves DMA descriptors, small, ~ <1 KB); main task stack stays 3584 only if no big stack arrays remain. Risk: low.
8. Minor: drop `full_path[1024]` to `PATH_MAX`-ish 256 (-768 B), remove unused `test_image` (-14 KB flash), use `DMA`-aligned `uint8_t` chunk with `__attribute__((aligned(4)))`.
Target end state: ~1-2 KB transient chunk for SD playback, optional 15-30 KB packed frame buffer only when drawing UI.

## 7. Other bugs found (not memory)
- GPIO25 is both SPI MISO and BUSY for the panel.
- Image list is single-pass (see section 2); node path memset uses `path_length` not `+2`.
- `sleep_ms(x)` macro lacks parentheses around the argument (`vTaskDelay(__us__ / portTICK_PERIOD_MS)`), so expressions like `a+b` misbehave.
- `graphics_frame_buffer_destroy` frees a static buffer if called; `_ensure_bounds` uses `>` not `>=`; Bresenham `err` logic is non-standard.
- MAX17048 reads only the SOC high byte; `ESP_ERROR_CHECK` aborts on any I2C error.

## 8. Refactor status (task/claude-refactor)
Done: build fixed; `epd_stream` pure-C streaming (host-tested); SD images stream straight to the panel through one 1000 B DMA chunk;
UI path uses packed 1bpp 20-row bands (`graphics_renderer_render(draw_cb, ctx)`); driver protocol is `init` (GPIO/SPI) + `wake` / `begin_bw` /
`begin_red` / `refresh` / `sleep`; clear_screen, partial refresh, soft-reset bug, test_image and the 151 KB static buffers removed; image list is circular
and never freed; MISO set to -1 (GPIO25 is BUSY); `sleep_ms`/`_KHZ`/`_MHZ` macros parenthesized.
Measured `pio run` RAM: 166324 B (50.8%) before -> 15564 B (4.7%) after; flash 302105 -> 302685 B.
Tests: `make -C test/host test` (must live outside `src/`, which is GLOBbed by CMake). No pio native env.

### Hardware verification needed: red polarity
Per the Waveshare epd4in2b V1 reference, 0xFF in plane 0x13 = no red. Not yet confirmed on this panel. If the output is red or ghosted, flip `CFG_DISPLAY_RED_NONE_BYTE` in `src/config/display_config.h`.
Also unverified on hardware: the 20 s-class refresh/wait timing, and that dropping the `0x02`/`0x10`-wait `clear_screen` leaves no ghosting.

# Host-side unit tests (no ESP-IDF). Run: make -C test/host test
CC ?= gcc
CFLAGS := -std=gnu11 -Wall -Wextra -Werror -I../../src
SRC := ../../src

# Default `make test` also runs the override build and the negative static-assert checks.
# Sequential: test-overrides cleans the binaries, so these must never run in parallel (-j).
.NOTPARALLEL:
test:
	$(MAKE) test-default
	$(MAKE) test-overrides
	$(MAKE) test-static-asserts

test-default: test_epd_stream test_frame test_config test_image_name test_ble_payload test_device_status
	./test_epd_stream
	./test_frame
	./test_config
	./test_image_name
	./test_ble_payload
	./test_device_status

# Rebuild + run every test with an alternate (296x128) geometry.
OVERRIDES := -DCFG_DISPLAY_W=296 -DCFG_DISPLAY_H=128 -DCFG_RENDER_CHUNK_BYTES=592 -DCFG_DISPLAY_SPI_MAX_TRANSFER_BYTES=592

test-overrides:
	$(MAKE) clean
	$(MAKE) test-default CFLAGS="$(CFLAGS) $(OVERRIDES)"
	$(MAKE) clean

# Each invalid override must FAIL to compile test_config.c (static asserts).
BAD_OVERRIDES := \
  -DCFG_RENDER_CHUNK_BYTES=990 \
  "-DCFG_RENDER_CHUNK_BYTES=1500 -DCFG_DISPLAY_SPI_MAX_TRANSFER_BYTES=1000" \
  -DCFG_DISPLAY_H=310 \
  -DCFG_DISPLAY_RED_NONE_BYTE=0x42 \
  -DCFG_DISPLAY_BW_WHITE_BYTE=0x42 \
  -DCFG_DISPLAY_W=401 \
  -DCFG_RENDER_IMAGE_Y_OFFSET=300

test-static-asserts:
	@$(CC) $(CFLAGS) -o test_config_neg test_config.c || { echo "FAIL: baseline test_config.c must compile"; exit 1; }
	@for o in $(BAD_OVERRIDES); do \
	  out=$$($(CC) $(CFLAGS) $$o -o test_config_neg test_config.c 2>&1); rc=$$?; \
	  if [ $$rc -eq 0 ]; then echo "FAIL: [$$o] compiled but must be rejected"; exit 1; \
	  elif ! echo "$$out" | grep -qiE "static assertion failed|static_assert"; then echo "FAIL: [$$o] failed for the wrong reason:"; echo "$$out"; exit 1; \
	  else echo "ok: [$$o] rejected by static assert"; fi; \
	done
	@$(RM) test_config_neg

test_image_name: test_image_name.c $(SRC)/storage/image_name.c $(SRC)/storage/image_name.h $(wildcard $(SRC)/config/*.h)
	$(CC) $(CFLAGS) -o $@ test_image_name.c $(SRC)/storage/image_name.c

test_epd_stream: test_epd_stream.c $(SRC)/epd/epd_stream.c $(SRC)/epd/epd_stream.h
	$(CC) $(CFLAGS) -o $@ test_epd_stream.c $(SRC)/epd/epd_stream.c

test_frame: test_frame.c $(SRC)/screen/frame.c $(SRC)/screen/frame.h $(SRC)/fonts/font16.c
	$(CC) $(CFLAGS) -o $@ test_frame.c $(SRC)/screen/frame.c $(SRC)/fonts/font16.c

test_config: test_config.c $(wildcard $(SRC)/config/*.h)
	$(CC) $(CFLAGS) -o $@ test_config.c

test_ble_payload: test_ble_payload.c $(SRC)/ble/ble_payload.c $(SRC)/ble/ble_payload.h $(wildcard $(SRC)/config/*.h) $(SRC)/status/device_status_types.h $(SRC)/utils/utf8.c $(SRC)/utils/utf8.h
	$(CC) $(CFLAGS) -o $@ test_ble_payload.c $(SRC)/ble/ble_payload.c $(SRC)/utils/utf8.c

test_device_status: test_device_status.c $(SRC)/status/device_status.c $(SRC)/status/device_status.h $(wildcard $(SRC)/config/*.h) $(SRC)/utils/utf8.c stubs/freertos/semphr.h
	$(CC) $(CFLAGS) -Istubs -o $@ test_device_status.c $(SRC)/status/device_status.c $(SRC)/utils/utf8.c

clean:
	rm -f test_epd_stream test_frame test_config test_image_name test_config_neg test_ble_payload test_device_status

.PHONY: test test-default test-overrides test-static-asserts clean

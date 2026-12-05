# Host-side unit tests (no ESP-IDF). Run: make -C test/host test
CC ?= gcc
CFLAGS := -std=gnu11 -Wall -Wextra -Werror -I../../src
SRC := ../../src

test: test_epd_stream test_frame test_config
	./test_epd_stream
	./test_frame
	./test_config

test_epd_stream: test_epd_stream.c $(SRC)/epd/epd_stream.c $(SRC)/epd/epd_stream.h
	$(CC) $(CFLAGS) -o $@ test_epd_stream.c $(SRC)/epd/epd_stream.c

test_frame: test_frame.c $(SRC)/screen/frame.c $(SRC)/screen/frame.h $(SRC)/fonts/font16.c
	$(CC) $(CFLAGS) -o $@ test_frame.c $(SRC)/screen/frame.c $(SRC)/fonts/font16.c

test_config: test_config.c $(wildcard $(SRC)/config/*.h)
	$(CC) $(CFLAGS) -o $@ test_config.c

clean:
	rm -f test_epd_stream test_frame test_config

.PHONY: test clean

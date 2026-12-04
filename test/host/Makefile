# Host-side unit tests (no ESP-IDF). Run: make -C test/host test
CC ?= gcc
CFLAGS := -std=gnu11 -Wall -Wextra -Werror -I../../src
SRC := ../../src

test: test_epd_stream
	./test_epd_stream

test_epd_stream: test_epd_stream.c $(SRC)/epd/epd_stream.c $(SRC)/epd/epd_stream.h
	$(CC) $(CFLAGS) -o $@ test_epd_stream.c $(SRC)/epd/epd_stream.c

clean:
	rm -f test_epd_stream test_frame

.PHONY: test clean

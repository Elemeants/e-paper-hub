/**
 * @file utf8.h
 * @author jdanypa@gmail.com (Elemeants)
 * @brief UTF-8 helpers (pure C).
 */
#pragma once

#include <stddef.h>

/**
 * Length of the longest prefix of `s` (examining at most `len` bytes) that is <= `max`
 * and does not end inside a multi-byte UTF-8 sequence.
 */
size_t utf8_prefix_len(const char* s, size_t len, size_t max);

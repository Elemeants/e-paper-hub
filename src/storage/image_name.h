/**
 * @file image_name.h
 * @brief Pure-C image file name predicate (no ESP-IDF headers, unit-tested on the host).
 */
#pragma once

#include <stdbool.h>

/**
 * True when the last extension of `name` equals CFG_STORAGE_IMAGE_EXT, compared case-insensitively.
 * A name that is only the extension (e.g. ".bin") also matches, as before.
 */
bool storage_is_image_name(const char* name);

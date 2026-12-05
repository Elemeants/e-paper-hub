/**
 * @file image_name.c
 */
#include "storage/image_name.h"

#include <string.h>
#include <strings.h>

#include "config/storage_config.h"

bool storage_is_image_name(const char* name) {
  if (!name) return false;
  const char* dot = strrchr(name, '.');
  return dot && strcasecmp(dot, CFG_STORAGE_IMAGE_EXT) == 0;
}

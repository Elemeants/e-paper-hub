#include <stdio.h>

#include "storage/image_name.h"

static int failures;
#define CHECK(c)                                          \
  do {                                                    \
    if (!(c)) {                                           \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
      failures++;                                         \
    }                                                     \
  } while (0)

int main(void) {
  CHECK(storage_is_image_name("a.bin"));
  CHECK(storage_is_image_name("a.BIN"));
  CHECK(storage_is_image_name("a.Bin"));
  CHECK(storage_is_image_name("my.photo.bin"));
  CHECK(!storage_is_image_name("a.bin.txt"));
  CHECK(!storage_is_image_name("abin"));
  CHECK(!storage_is_image_name("a"));
  CHECK(!storage_is_image_name("a.bi"));
  CHECK(!storage_is_image_name(""));
  CHECK(!storage_is_image_name(NULL));
  CHECK(storage_is_image_name(".bin")); /* extension-only name matches (unchanged behaviour) */
  if (failures) {
    printf("%d failure(s)\n", failures);
    return 1;
  }
  printf("test_image_name: OK\n");
  return 0;
}

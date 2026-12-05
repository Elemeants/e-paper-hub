/* Compile-time guard: the config headers' _Static_asserts must hold for the active build flags. */
#include <stdio.h>

#include "config/render_config.h"

#if !defined(CFG_DISPLAY_W_OVERRIDDEN) && CFG_DISPLAY_W == 400 && CFG_DISPLAY_H == 300 && \
    CFG_RENDER_CHUNK_BYTES == 1000 && CFG_RENDER_IMAGE_Y_OFFSET == 21
_Static_assert(CFG_DISPLAY_ROW_BYTES == 50, "default row bytes");
_Static_assert(CFG_DISPLAY_PLANE_BYTES == 15000, "default plane bytes");
_Static_assert(CFG_RENDER_BAND_ROWS == 20, "default band rows");
_Static_assert(CFG_RENDER_IMAGE_READ_BYTES == 13950, "default image read bytes");
#endif

int main(void) {
  printf("test_config: OK\n");
  return 0;
}

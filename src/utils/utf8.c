/**
 * @file utf8.c
 * @author jdanypa@gmail.com (Elemeants)
 * @brief UTF-8 helpers (pure C).
 */
#include "utils/utf8.h"

#include <stdint.h>

#define UTF8_CONT_MASK 0xC0
#define UTF8_CONT_TAG 0x80
#define UTF8_LEAD2_MASK 0xE0
#define UTF8_LEAD2_TAG 0xC0
#define UTF8_LEAD3_MASK 0xF0
#define UTF8_LEAD3_TAG 0xE0
#define UTF8_LEAD4_MASK 0xF8
#define UTF8_LEAD4_TAG 0xF0
#define UTF8_MAX_SEQ 4
/** Private functions */

static size_t _utf8_seq_len(uint8_t lead) {
  if ((lead & UTF8_LEAD2_MASK) == UTF8_LEAD2_TAG) return 2;
  if ((lead & UTF8_LEAD3_MASK) == UTF8_LEAD3_TAG) return 3;
  if ((lead & UTF8_LEAD4_MASK) == UTF8_LEAD4_TAG) return 4;
  return 1;
}

/** Public functions */

size_t utf8_prefix_len(const char* s, size_t len, size_t max) {
  if (!s) return 0;
  size_t n = len < max ? len : max;
  /* A cut that lands before a continuation byte splits a sequence: back up. */
  while (n > 0 && n < len && ((uint8_t)s[n] & UTF8_CONT_MASK) == UTF8_CONT_TAG) {
    n--;
  }
  /* The kept part must not end with an incomplete sequence either. */
  for (size_t back = 1; back <= UTF8_MAX_SEQ && back <= n; back++) {
    const uint8_t b = (uint8_t)s[n - back];
    if ((b & UTF8_CONT_MASK) == UTF8_CONT_TAG) continue;
    if (_utf8_seq_len(b) > back) n -= back;
    break;
  }
  return n;
}

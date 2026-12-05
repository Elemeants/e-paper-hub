#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config/ble_config.h"
#include "ble/ble_payload.h"
#include "utils/utf8.h"

static int failures;
#define CHECK(c)                                          \
  do {                                                    \
    if (!(c)) {                                           \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
      failures++;                                         \
    }                                                     \
  } while (0)

static device_status_t make_status(void) {
  device_status_t st;
  memset(&st, 0, sizeof(st));
  return st;
}

static int bytes_eq(const uint8_t* a, const uint8_t* b, size_t n) {
  return memcmp(a, b, n) == 0;
}

/* 1. Endianness */
static void test_endianness(void) {
  device_status_t st = make_status();
  uint8_t out[CFG_BLE_PAYLOAD_CACHE_MAX];

  st.image_count = 0x1234;
  CHECK(ble_payload_encode_image(&st, out, sizeof(out)) == CFG_BLE_IMAGE_HEADER_LEN);
  CHECK(out[2] == 0x34 && out[3] == 0x12);

  CHECK(ble_payload_encode_build(0x01020304, "", out, sizeof(out)) == 4);
  CHECK(bytes_eq(out, (const uint8_t[]){0x04, 0x03, 0x02, 0x01}, 4));

  st.battery_mv = 0x1234;
  CHECK(ble_payload_encode_voltage(&st, out, sizeof(out)) == 2);
  CHECK(out[0] == 0x34 && out[1] == 0x12);
}

/* 2. Battery */
static void test_battery(void) {
  device_status_t st = make_status();
  uint8_t out[4];
  const uint8_t in[] = {0, 55, 100, 101, 255};
  const uint8_t exp[] = {0, 55, 100, 100, 100};
  for (size_t i = 0; i < sizeof(in); i++) {
    st.battery_pct = in[i];
    CHECK(ble_payload_encode_battery(&st, out, sizeof(out)) == 1);
    CHECK(out[0] == exp[i]);
  }
}

/* 3. Image layout */
static void test_image_layout(void) {
  device_status_t st = make_status();
  uint8_t out[CFG_BLE_PAYLOAD_CACHE_MAX];
  st.image_index = 0x0102;
  st.image_count = 0x0304;
  st.render_state = DEVICE_RENDER_RENDERING;
  strcpy(st.image_name, "a.bin");
  CHECK(ble_payload_encode_image(&st, out, sizeof(out)) == 10);
  CHECK(bytes_eq(out, (const uint8_t[]){0x02, 0x01, 0x04, 0x03, 0x01, 'a', '.', 'b', 'i', 'n'}, 10));

  st.image_name[0] = '\0';
  CHECK(ble_payload_encode_image(&st, out, sizeof(out)) == CFG_BLE_IMAGE_HEADER_LEN);
}

/* 4. Filename truncation */
static void test_image_truncation(void) {
  device_status_t st = make_status();
  uint8_t out[CFG_BLE_PAYLOAD_CACHE_MAX];

  memset(st.image_name, 'x', CFG_BLE_IMAGE_NAME_MAX); /* snapshot holds at most 64 chars */
  CHECK(ble_payload_encode_image(&st, out, sizeof(out)) ==
        CFG_BLE_IMAGE_HEADER_LEN + CFG_BLE_IMAGE_NAME_MAX);

  /* A 100 char source is longer than the snapshot buffer: the encoder still caps at 64. */
  char src[101];
  memset(src, 'y', 100);
  src[100] = '\0';
  CHECK(utf8_prefix_len(src, 100, CFG_BLE_IMAGE_NAME_MAX) == 64);

  CHECK(ble_payload_encode_image(&st, out, 20) == 20);
  CHECK(ble_payload_encode_image(&st, out, 4) == 0);
  CHECK(ble_payload_encode_image(&st, out, 0) == 0);

  /* 2-byte char (U+00E9) straddling the 64 B limit is dropped whole. */
  memset(&st, 0, sizeof(st));
  memset(st.image_name, 'a', 63);
  st.image_name[63] = (char)0xC3;
  st.image_name[64] = (char)0xA9;
  CHECK(ble_payload_encode_image(&st, out, sizeof(out)) == CFG_BLE_IMAGE_HEADER_LEN + 63);
  CHECK(out[CFG_BLE_IMAGE_HEADER_LEN + 62] == 'a');

  /* Same char fully inside the limit is kept. */
  memset(&st, 0, sizeof(st));
  memset(st.image_name, 'a', 62);
  st.image_name[62] = (char)0xC3;
  st.image_name[63] = (char)0xA9;
  CHECK(ble_payload_encode_image(&st, out, sizeof(out)) == CFG_BLE_IMAGE_HEADER_LEN + 64);

  /* Cap-driven cut inside a 3-byte sequence: "ab" + U+20AC (E2 82 AC), cap leaves 3 B. */
  memset(&st, 0, sizeof(st));
  strcpy(st.image_name, "ab\xE2\x82\xAC");
  CHECK(ble_payload_encode_image(&st, out, CFG_BLE_IMAGE_HEADER_LEN + 3) ==
        CFG_BLE_IMAGE_HEADER_LEN + 2);
  CHECK(ble_payload_encode_image(&st, out, CFG_BLE_IMAGE_HEADER_LEN + 5) ==
        CFG_BLE_IMAGE_HEADER_LEN + 5);
}

/* utf8_prefix_len edge cases */
static void test_utf8_prefix(void) {
  /* 4-byte sequence (U+1F600) after "ab", cut at every position. */
  const char four[] = "ab\xF0\x9F\x98\x80";
  const size_t len = 6;
  const size_t expect[] = {0, 1, 2, 2, 2, 2, 6}; /* max 0..6 */
  for (size_t max = 0; max <= len; max++) {
    CHECK(utf8_prefix_len(four, len, max) == expect[max]);
  }
  CHECK(utf8_prefix_len(four, len, 100) == len);

  /* Trailing lone lead byte with n == len is dropped. */
  CHECK(utf8_prefix_len("ab\xC3", 3, 10) == 2);
  CHECK(utf8_prefix_len("ab\xE2\x82", 4, 10) == 2);

  /* Stray continuation bytes (no lead) are kept as is, never reading out of range. */
  CHECK(utf8_prefix_len("\x80\x80", 2, 10) == 2);
  CHECK(utf8_prefix_len("a\x80\x80\x80\x80\x80", 6, 3) <= 3);

  /* Invalid 0xFF lead is treated as a single byte. */
  CHECK(utf8_prefix_len("a\xFF" "b", 3, 10) == 3);
  CHECK(utf8_prefix_len("a\xFF", 2, 10) == 2);

  /* max == 0, NULL */
  CHECK(utf8_prefix_len("abc", 3, 0) == 0);
  CHECK(utf8_prefix_len(NULL, 3, 5) == 0);
  CHECK(utf8_prefix_len("", 0, 5) == 0);
}

/* 5. HW flags */
static void test_hw(void) {
  device_status_t st = make_status();
  uint8_t out[8];

  CHECK(ble_payload_encode_hw(&st, out, sizeof(out)) == CFG_BLE_HW_PAYLOAD_LEN);
  CHECK(bytes_eq(out, (const uint8_t[]){0, 0, 0, 0}, 4));

  st.screen_status = 7;
  CHECK(ble_payload_encode_hw(&st, out, sizeof(out)) == 4);
  CHECK(out[0] == (1U << CFG_BLE_HW_FLAG_SCREEN_FAULT_BIT) && out[1] == 7);

  st = make_status();
  st.sdcard_status = 9;
  ble_payload_encode_hw(&st, out, sizeof(out));
  CHECK(out[0] == (1U << CFG_BLE_HW_FLAG_SDCARD_FAULT_BIT) && out[2] == 9);

  st = make_status();
  st.batt_sensor_status = 1;
  ble_payload_encode_hw(&st, out, sizeof(out));
  CHECK(out[0] == (1U << CFG_BLE_HW_FLAG_BATT_FAULT_BIT) && out[3] == 1);

  st = make_status();
  st.render_disabled = true;
  ble_payload_encode_hw(&st, out, sizeof(out));
  CHECK(out[0] == (1U << CFG_BLE_HW_FLAG_RENDER_DISABLED_BIT));

  /* Everything faulty: bit3 and bits5-7 stay 0. */
  st.screen_status = st.sdcard_status = st.batt_sensor_status = 0xFF;
  ble_payload_encode_hw(&st, out, sizeof(out));
  CHECK(out[0] == 0x17);
  CHECK((out[0] & 0x08) == 0 && (out[0] & 0xE0) == 0);
  CHECK(out[1] == 0xFF && out[2] == 0xFF && out[3] == 0xFF);
}

/* 6. Build info */
static void test_build(void) {
  uint8_t out[CFG_BLE_PAYLOAD_CACHE_MAX];
  CHECK(ble_payload_encode_build(0xAABBCCDD, "v1.2", out, sizeof(out)) == 8);
  CHECK(bytes_eq(out, (const uint8_t[]){0xDD, 0xCC, 0xBB, 0xAA, 'v', '1', '.', '2'}, 8));

  char longv[80];
  memset(longv, 'v', sizeof(longv) - 1);
  longv[sizeof(longv) - 1] = '\0';
  CHECK(ble_payload_encode_build(1, longv, out, sizeof(out)) ==
        CFG_BLE_BUILD_HEADER_LEN + CFG_BLE_FW_VERSION_MAX);
  CHECK(ble_payload_encode_build(1, NULL, out, sizeof(out)) == CFG_BLE_BUILD_HEADER_LEN);
  CHECK(ble_payload_encode_build(1, "abc", out, 3) == 0);
}

/* 7. Voltage */
static void test_voltage(void) {
  CHECK(ble_payload_vcell_raw_to_mv(53760) == 4200);
  CHECK(ble_payload_vcell_raw_to_mv(0) == 0);
  CHECK(ble_payload_vcell_raw_to_mv(0xFFFF) == 5119);
}

/* 8. NULL pointers and guard bytes */
#define GUARD 16
#define GUARD_BYTE 0xA5

static int guards_intact(const uint8_t* buf, size_t cap) {
  for (size_t i = 0; i < GUARD; i++) {
    if (buf[i] != GUARD_BYTE || buf[GUARD + cap + i] != GUARD_BYTE) return 0;
  }
  return 1;
}

typedef size_t (*encode_fn)(const device_status_t*, uint8_t*, size_t);

static size_t encode_build_adapter(const device_status_t* st, uint8_t* out, size_t cap) {
  (void)st;
  return ble_payload_encode_build(1, "version-string", out, cap);
}

static void test_bounds(void) {
  device_status_t st = make_status();
  strcpy(st.image_name, "some-long-image-name.bin");
  st.battery_pct = 50;
  st.render_disabled = true;

  CHECK(ble_payload_encode_battery(NULL, (uint8_t[1]){0}, 1) == 0);
  CHECK(ble_payload_encode_battery(&st, NULL, 1) == 0);
  CHECK(ble_payload_encode_image(NULL, (uint8_t[8]){0}, 8) == 0);
  CHECK(ble_payload_encode_image(&st, NULL, 8) == 0);
  CHECK(ble_payload_encode_hw(NULL, (uint8_t[8]){0}, 8) == 0);
  CHECK(ble_payload_encode_hw(&st, NULL, 8) == 0);
  CHECK(ble_payload_encode_voltage(NULL, (uint8_t[8]){0}, 8) == 0);
  CHECK(ble_payload_encode_voltage(&st, NULL, 8) == 0);
  CHECK(ble_payload_encode_build(1, "x", NULL, 8) == 0);

  const encode_fn fns[] = {ble_payload_encode_battery, ble_payload_encode_image,
                           ble_payload_encode_hw, ble_payload_encode_voltage,
                           encode_build_adapter};
  for (size_t f = 0; f < sizeof(fns) / sizeof(fns[0]); f++) {
    for (size_t cap = 0; cap <= CFG_BLE_PAYLOAD_CACHE_MAX; cap++) {
      /* Exact-size heap block between guard bands (also visible to ASan). */
      uint8_t* block = malloc(GUARD + cap + GUARD);
      memset(block, GUARD_BYTE, GUARD + cap + GUARD);
      const size_t n = fns[f](&st, block + GUARD, cap);
      CHECK(n <= cap);
      CHECK(guards_intact(block, cap));
      free(block);
    }
  }
}

int main(void) {
  test_endianness();
  test_battery();
  test_image_layout();
  test_image_truncation();
  test_utf8_prefix();
  test_hw();
  test_build();
  test_voltage();
  test_bounds();
  if (failures) {
    printf("%d failure(s)\n", failures);
    return 1;
  }
  printf("test_ble_payload: all passed\n");
  return 0;
}

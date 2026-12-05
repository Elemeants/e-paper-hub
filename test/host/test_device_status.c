#include <stdio.h>
#include <string.h>

#include "status/device_status.h"

int stub_mutex_depth;

static int failures;
#define CHECK(c)                                          \
  do {                                                    \
    if (!(c)) {                                           \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
      failures++;                                         \
    }                                                     \
  } while (0)

static uint32_t last_mask;
static int cb_calls;
static int depth_in_cb = -1;

static void cb(uint32_t mask, void* ctx) {
  (void)ctx;
  last_mask = mask;
  cb_calls++;
  depth_in_cb = stub_mutex_depth; /* must be 0: callback runs after unlock */
}

static void reset(void) {
  device_status_init();
  device_status_register_cb(cb, NULL);
  last_mask = 0;
  cb_calls = 0;
}

static void test_change_detection(void) {
  device_status_t st;
  reset();

  device_status_set_hw(0, 0, 0, false);
  CHECK(cb_calls == 0); /* unchanged */
  device_status_set_hw(1, 0, 0, false);
  CHECK(cb_calls == 1 && last_mask == DEVICE_STATUS_FIELD_HW);
  CHECK(depth_in_cb == 0);
  device_status_set_hw(1, 0, 0, false);
  CHECK(cb_calls == 1);

  device_status_set_image(1, 3, "a.bin", DEVICE_RENDER_RENDERING);
  CHECK(cb_calls == 2 && last_mask == DEVICE_STATUS_FIELD_IMAGE);
  device_status_set_image(1, 3, "a.bin", DEVICE_RENDER_RENDERING);
  CHECK(cb_calls == 2);
  device_status_set_render_state(DEVICE_RENDER_IDLE);
  CHECK(cb_calls == 3 && last_mask == DEVICE_STATUS_FIELD_IMAGE);
  device_status_set_render_state(DEVICE_RENDER_IDLE);
  CHECK(cb_calls == 3);

  device_status_get(&st);
  CHECK(st.screen_status == 1 && st.image_index == 1 && st.image_count == 3);
  CHECK(strcmp(st.image_name, "a.bin") == 0 && st.render_state == DEVICE_RENDER_IDLE);

  device_status_set_battery(50, 3700);
  CHECK(last_mask == (DEVICE_STATUS_FIELD_BATTERY | DEVICE_STATUS_FIELD_VOLTAGE));
  cb_calls = 0;
  device_status_set_battery(50, 3700);
  CHECK(cb_calls == 0);
}

static void test_image_atomic(void) {
  device_status_t st;
  reset();
  device_status_set_image(2, 5, "b.bin", DEVICE_RENDER_FAILED);
  CHECK(cb_calls == 1); /* one callback for index, count, name and state */
  device_status_get(&st);
  CHECK(st.image_index == 2 && st.image_count == 5 && st.render_state == DEVICE_RENDER_FAILED);
}

static void test_battery_delta(void) {
  reset();
  device_status_set_battery(80, 0);
  CHECK(cb_calls == 1 && last_mask == DEVICE_STATUS_FIELD_BATTERY);
  device_status_set_battery(80, 0);
  CHECK(cb_calls == 1); /* below the delta */
  device_status_set_battery(79, 0);
  CHECK(cb_calls == 2); /* delta of 1 reached */

  /* Slow drift measured against the last notified value still notifies. */
  device_status_set_battery(79, 0);
  CHECK(cb_calls == 2);
  device_status_set_battery(78, 0);
  CHECK(cb_calls == 3);
  device_status_set_battery(79, 0);
  CHECK(cb_calls == 4);
}

static void test_name_truncation(void) {
  device_status_t st;
  char longname[200];
  reset();

  memset(longname, 'n', sizeof(longname) - 1);
  longname[sizeof(longname) - 1] = '\0';
  device_status_set_image(1, 1, longname, DEVICE_RENDER_IDLE);
  device_status_get(&st);
  CHECK(strlen(st.image_name) == CFG_STATUS_IMAGE_NAME_MAX);

  /* 2-byte char straddling the limit is dropped whole. */
  memset(longname, 'a', CFG_STATUS_IMAGE_NAME_MAX - 1);
  longname[CFG_STATUS_IMAGE_NAME_MAX - 1] = (char)0xC3;
  longname[CFG_STATUS_IMAGE_NAME_MAX] = (char)0xA9;
  longname[CFG_STATUS_IMAGE_NAME_MAX + 1] = '\0';
  device_status_set_image(1, 1, longname, DEVICE_RENDER_IDLE);
  device_status_get(&st);
  CHECK(strlen(st.image_name) == CFG_STATUS_IMAGE_NAME_MAX - 1);

  device_status_set_image(1, 1, NULL, DEVICE_RENDER_IDLE);
  device_status_get(&st);
  CHECK(st.image_name[0] == '\0');
}

static void test_batt_status_mask(void) {
  device_status_t st;
  reset();
  device_status_set_batt_status(1);
  CHECK(cb_calls == 1 && last_mask == DEVICE_STATUS_FIELD_HW);
  device_status_set_batt_status(1);
  CHECK(cb_calls == 1);
  device_status_get(&st);
  CHECK(st.batt_sensor_status == 1);
  device_status_set_batt_status(0);
  CHECK(cb_calls == 2 && last_mask == DEVICE_STATUS_FIELD_HW);
}

int main(void) {
  test_change_detection();
  test_image_atomic();
  test_battery_delta();
  test_name_truncation();
  test_batt_status_mask();
  if (failures) {
    printf("%d failure(s)\n", failures);
    return 1;
  }
  printf("test_device_status: all passed\n");
  return 0;
}

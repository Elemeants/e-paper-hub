#include "hub.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "config/render_config.h"
#include "config/storage_config.h"
#include "storage/image_name.h"
#include "epd/epd_stream.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "status/device_status.h"
#include "utils/timing.h"

/** Private variables */

static const char* TAG = "hub";
static const char* LOGO =
    "  _____                      _    _       _     \n"
    "  |  __ \\                    | |  | |     | |    \n"
    "  | |__) |_ _ _ __   ___ _ __| |__| |_   _| |__  \n"
    "  |  ___/ _` | '_ \\ / _ \\ '__|  __  | | | | '_ \\ \n"
    "  | |  | (_| | |_) |  __/ |  | |  | | |_| | |_) |\n"
    "  |_|   \\__,_| .__/ \\___|_|  |_|  |_|\\__,_|_.__/ \n"
    "              | |                                \n"
    "              |_|                                \n";

/** Public variables */

e_paper_hub_system_stats_t e_paper_hub_dev;

/** Private functions */

static void _append_image_path(const char* path) {
  static ImageNode* last_node = NULL;

  const size_t path_length = strlen(path);

  ImageNode* new_node = (ImageNode*)calloc(1, sizeof(ImageNode));
  char* new_path_buffer = (char*)malloc(path_length + 1U);
  if (!new_node || !new_path_buffer) {
    ESP_LOGE(TAG, "Out of memory adding %s", path);
    free(new_node);
    free(new_path_buffer);
    return;
  }

  strcpy(new_path_buffer, path);
  new_node->path = new_path_buffer;
  new_node->index = ++e_paper_hub_dev.image_count;

  if (last_node) {
    last_node->next = new_node;
  }

  last_node = new_node;

  if (!e_paper_hub_dev.images) {
    e_paper_hub_dev.images = last_node;
  }
}

void _print_sys_info() {
  printf(LOGO);
  printf(" Firmware Version: %s\n", FIRMWARE_VERSION);
  printf(" Build time: %u\n", BUILD_TIME_UNIX);
}

void _driver_inits() {
  // Driver inits
  uint8_t err =
      max17048_i2c_driver_init(e_paper_hub_dev._settings.battery_reader_config);
  if (err) {
    e_paper_hub_dev.status.batt_sensor_status = err;
  }

  err = ws42_driver_init(e_paper_hub_dev._settings.screen_config);
  if (err) {
    ESP_LOGE(TAG, "Error initializing the screen driver, stopping!");
    e_paper_hub_dev.status.screen_status = err;
    return;
  }

  err = sdcard_driver_init(e_paper_hub_dev._settings.sdcard_config);
  if (err) {
    ESP_LOGE(TAG, "Error initializing the sdcard driver, stopping!");
    e_paper_hub_dev.status.sdcard_status = err;
    return;  // FIX: Return early on SD init failure
  }
}

void _configure_image_loop() {
  static char full_path[CFG_STORAGE_PATH_MAX];

  DIR* d;
  struct dirent* dir;
  struct stat st;

  // Once SD Card is loaded, open the sdcard directory to find images.
  d = opendir(CFG_STORAGE_MOUNT_POINT);
  if (!d) {
    return;
  }

  // Iterate over the files/folders in the sdcard.
  while ((dir = readdir(d)) != NULL) {
    // Skip . and .. entries
    if (strcmp(dir->d_name, ".") == 0 || strcmp(dir->d_name, "..") == 0) {
      continue;
    }

    // Construct full path to check file type
    memset(full_path, 0x00, sizeof(full_path));
    if (snprintf(full_path, sizeof(full_path), "%s/%s", CFG_STORAGE_MOUNT_POINT,
                 dir->d_name) >= (int)sizeof(full_path)) {
      ESP_LOGW(TAG, "Path too long, skipping %s", dir->d_name);
      continue;
    }

    // If the path referes to a File continue.
    if (stat(full_path, &st) == 0 && S_ISREG(st.st_mode)) {
      ESP_LOGI(TAG, "File: %s", dir->d_name);

      // If image files found, append them to the linked list of images.
      if (storage_is_image_name(dir->d_name)) {
        ESP_LOGI(TAG, " _append_image_path(%s)", dir->d_name);
        _append_image_path(full_path);
      }
    }
  }
  closedir(d);

  ImageNode* node = e_paper_hub_dev.images;
  ESP_LOGI(TAG, "Images found");
  while (node) {
    ESP_LOGI(TAG, "- %s", node->path);
    node = node->next;
  }
}

/** Public functions */

void hub_initialize(const e_paper_hub_peripherals_config_t settings) {
  _print_sys_info();

  // Copy settings to the global struct
  memset(&e_paper_hub_dev, 0x00, sizeof(e_paper_hub_dev));
  e_paper_hub_dev._settings = settings;

  ESP_LOGI(TAG, "calling _driver_inits");
  _driver_inits();

  if (e_paper_hub_dev.status.screen_status == 0 &&
      e_paper_hub_dev.status.sdcard_status == 0) {
    ESP_LOGI(TAG, "calling _configure_image_loop");
    _configure_image_loop();
  } else {
    ESP_LOGE(TAG, "Hardware init failed, image loop disabled");
  }

  ESP_LOGI(TAG, "initialization finished!");
}

uint16_t hub_get_image_count(void) {
  return e_paper_hub_dev.image_count;
}

bool hub_is_ready(void) {
  return e_paper_hub_dev.status.screen_status == 0 &&
         e_paper_hub_dev.status.sdcard_status == 0;
}

/** Returns the file name of an image path without the storage mount point prefix. */
static const char* _image_display_name(const char* path) {
  const size_t prefix_len = strlen(CFG_STORAGE_MOUNT_POINT);
  if (strncmp(path, CFG_STORAGE_MOUNT_POINT, prefix_len) == 0 &&
      path[prefix_len] == '/') {
    return path + prefix_len + 1;
  }
  return path;
}

static ssize_t _file_read(void* ctx, uint8_t* dst, size_t n) {
  size_t got = fread(dst, 1, n, (FILE*)ctx);
  // A short read is EOF (padded by the stream) unless the stream has an error.
  if (got < n && ferror((FILE*)ctx)) return -1;
  return (ssize_t)got;
}

void hub_render_next_image() {
  // Cursor into the (never freed) image list; wraps back to the head.
  static ImageNode* cursor = NULL;

  if (!cursor) {
    cursor = e_paper_hub_dev.images;
  }
  if (!cursor) {
    ESP_LOGE(TAG, "Critical error! no image found!");
    device_status_set_render_state(DEVICE_RENDER_FAILED);
    return;
  }
  ImageNode* image = cursor;
  cursor = image->next;

  device_status_set_image(image->index, e_paper_hub_dev.image_count,
                          _image_display_name(image->path), DEVICE_RENDER_RENDERING);

  ESP_LOGI(TAG, "Reading file: %s", image->path);
  FILE* image_file = fopen(image->path, "rb");
  if (!image_file) {
    ESP_LOGE(TAG, "Image in %s not found", image->path);
    device_status_set_render_state(DEVICE_RENDER_FAILED);
    return;
  }

  // Image files are 15000 B (full 400x300 plane). Because the image is shifted
  // down by CFG_RENDER_IMAGE_Y_OFFSET rows, only CFG_RENDER_IMAGE_READ_BYTES (13950 B
  // by default) are read; the last CFG_RENDER_IMAGE_Y_OFFSET rows are clipped.
  if (fseek(image_file, 0, SEEK_END) == 0) {
    const long size = ftell(image_file);
    if (size < 0) {
      ESP_LOGW(TAG, "Could not determine size of %s", image->path);
    } else if (size != CFG_DISPLAY_PLANE_BYTES) {
      ESP_LOGW(TAG, "%s is %ld bytes, expected %d", image->path, size,
               CFG_DISPLAY_PLANE_BYTES);
    }
    fseek(image_file, 0, SEEK_SET);
  }

  uint8_t* chunk = heap_caps_malloc(CFG_RENDER_CHUNK_BYTES, MALLOC_CAP_DMA);
  if (!chunk) {
    ESP_LOGE(TAG, "No memory for the DMA chunk");
    fclose(image_file);
    device_status_set_render_state(DEVICE_RENDER_FAILED);
    return;
  }

  int err = ws42_driver_wake() != ESP_OK;
  if (err) {
    ESP_LOGE(TAG, "Display wake failed");
  } else {
    ws42_driver_begin_bw();
    err = epd_stream_bw_plane(chunk, CFG_RENDER_CHUNK_BYTES, CFG_RENDER_IMAGE_Y_OFFSET,
                              _file_read, image_file,
                              ws42_driver_stream_sink, NULL);
  }
  if (!err) {
    ws42_driver_begin_red();
    err = epd_stream_fill(chunk, CFG_RENDER_CHUNK_BYTES, CFG_DISPLAY_PLANE_BYTES,
                          CFG_DISPLAY_RED_NONE_BYTE,
                          ws42_driver_stream_sink, NULL);
  }
  if (err) {
    ESP_LOGE(TAG, "Rendering failed (display or SD read error), skipping refresh");
  } else {
    err = ws42_driver_refresh() != ESP_OK;
  }
  ws42_driver_sleep();
  device_status_set_render_state(err ? DEVICE_RENDER_FAILED : DEVICE_RENDER_IDLE);

  free(chunk);
  fclose(image_file);
}

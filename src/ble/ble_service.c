/**
 * @file ble_service.c
 * @author jdanypa@gmail.com (Elemeants)
 * @brief NimBLE status service: advertising, GATT table, Just Works bonding, notify.
 */
#include "ble/ble_service.h"

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "config/ble_config.h"
#include "ble/ble_payload.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "host/ble_hs.h"
#include "host/ble_uuid.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "nvs_flash.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "status/device_status.h"
#include "store/config/ble_store_config.h"

/** Not declared in the installed store header. */
void ble_store_config_init(void);

_Static_assert(CFG_BLE_SM_IO_CAP == BLE_HS_IO_NO_INPUT_OUTPUT, "io cap");
_Static_assert(CFG_BLE_SM_KEY_DIST ==
                   (BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID),
               "key dist");

#define ADV_UNITS(ms) ((uint16_t)(((ms) * CFG_BLE_US_PER_MS) / CFG_BLE_ADV_UNIT_US))
#define BLE_NO_CONN BLE_HS_CONN_HANDLE_NONE

/** Characteristic identifiers (access_cb argument and per-char state index) */
typedef enum {
  CHR_BATTERY = 0,
  CHR_IMAGE,
  CHR_HW,
  CHR_BUILD,
  CHR_COUNT,         /* encoded characteristics: have a cache slot */
  CHR_DIS_MANUFACTURER = CHR_COUNT,
  CHR_DIS_MODEL,
  CHR_DIS_HW_REV,
  CHR_DIS_FW_REV,
  CHR_DIS_SW_REV,
} chr_id_e;

#define NOTIFIABLE_COUNT CHR_BUILD /* battery, image, hw */

/** Private variables */

static const char* TAG = "ble";

static const ble_uuid128_t svc_uuid = BLE_UUID128_INIT(CFG_BLE_UUID_BYTES(CFG_BLE_UUID_BASE_ID));
static const ble_uuid128_t chr_image_uuid =
    BLE_UUID128_INIT(CFG_BLE_UUID_BYTES(CFG_BLE_UUID_CHR_ID_IMAGE));
static const ble_uuid128_t chr_hw_uuid =
    BLE_UUID128_INIT(CFG_BLE_UUID_BYTES(CFG_BLE_UUID_CHR_ID_HW_STATUS));
static const ble_uuid128_t chr_build_uuid =
    BLE_UUID128_INIT(CFG_BLE_UUID_BYTES(CFG_BLE_UUID_CHR_ID_BUILD_INFO));

static const ble_uuid16_t adv_battery_uuid = BLE_UUID16_INIT(CFG_BLE_UUID16_SVC_BATTERY);

static uint8_t own_addr_type;
static char device_name[CFG_BLE_DEVICE_NAME_MAX + 1];
static uint16_t conn_handle = BLE_NO_CONN;
static uint16_t val_handles[CHR_COUNT];

/** Per-connection read cache (torn-read protection for Read Blob). */
static struct {
  uint8_t data[CFG_BLE_PAYLOAD_CACHE_MAX];
  size_t len;
  bool valid;
} read_cache[CHR_COUNT];

/** Rate-limited notify state (touched only from the host task, except `pending`). */
static struct {
  struct ble_npl_event event;
  struct ble_npl_callout callout;
  atomic_bool pending;
  int64_t last_ms;
} notify_state[NOTIFIABLE_COUNT];

static const uint32_t notify_field_mask[NOTIFIABLE_COUNT] = {
  [CHR_BATTERY] = DEVICE_STATUS_FIELD_BATTERY,
  [CHR_IMAGE] = DEVICE_STATUS_FIELD_IMAGE,
  [CHR_HW] = DEVICE_STATUS_FIELD_HW,
};

static struct ble_npl_callout adv_retry_callout;

/** Private functions (forward) */

static int _gap_event(struct ble_gap_event* event, void* arg);
static void _start_advertising(void);
static void _on_sync(void);
static bool addr_ready = false;

/** Private functions */

static void _log_heap(const char* where) {
  ESP_LOGI(TAG, "heap (%s): free %u, min free %u", where,
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT),
           (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
}

static void _clear_cache(void) {
  memset(read_cache, 0, sizeof(read_cache));
}

static size_t _encode(chr_id_e id, uint8_t* out, size_t cap) {
  device_status_t st;
  switch (id) {
    case CHR_BATTERY:
      device_status_get(&st);
      return ble_payload_encode_battery(&st, out, cap);
    case CHR_IMAGE:
      device_status_get(&st);
      return ble_payload_encode_image(&st, out, cap);
    case CHR_HW:
      device_status_get(&st);
      return ble_payload_encode_hw(&st, out, cap);
    case CHR_BUILD:
      return ble_payload_encode_build(BUILD_TIME_UNIX, FIRMWARE_VERSION, out, cap);
    default:
      return 0;
  }
}

static const char* _dis_string(chr_id_e id) {
  switch (id) {
    case CHR_DIS_MANUFACTURER: return CFG_BLE_MANUFACTURER;
    case CHR_DIS_MODEL: return CFG_BLE_MODEL_NUMBER;
    case CHR_DIS_HW_REV: return CFG_BLE_HW_REVISION;
    case CHR_DIS_FW_REV: return FIRMWARE_VERSION;
    case CHR_DIS_SW_REV: return esp_get_idf_version();
    default: return NULL;
  }
}

static int _access_cb(uint16_t conn, uint16_t attr_handle,
                      struct ble_gatt_access_ctxt* ctxt, void* arg) {
  (void)attr_handle;
  const chr_id_e id = (chr_id_e)(uintptr_t)arg;

  if (ctxt->op != BLE_GATT_ACCESS_OP_READ_CHR) {
    return BLE_ATT_ERR_UNLIKELY;
  }

  if (id >= CHR_COUNT) {
    const char* str = _dis_string(id);
    if (!str) return BLE_ATT_ERR_UNLIKELY;
    return os_mbuf_append(ctxt->om, str, strlen(str)) == 0
               ? 0
               : BLE_ATT_ERR_INSUFFICIENT_RES;
  }

  uint8_t local[CFG_BLE_PAYLOAD_CACHE_MAX];
  const uint8_t* data;
  size_t len;

  if (conn == BLE_NO_CONN) {
    /* ble_gatts_chr_updated(): encode locally, leave the cache untouched. */
    len = _encode(id, local, sizeof(local));
    data = local;
  } else {
    /* Offset 0 refreshes the cache; Read Blob (offset > 0) is served from it.
     * The stack applies the offset itself, we always append the full value. */
    if (ctxt->offset == 0 || !read_cache[id].valid) {
      read_cache[id].len = _encode(id, read_cache[id].data, sizeof(read_cache[id].data));
      read_cache[id].valid = true;
    }
    len = read_cache[id].len;
    data = read_cache[id].data;
  }
  if (len == 0) return BLE_ATT_ERR_UNLIKELY;
  return os_mbuf_append(ctxt->om, data, len) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}

/** Notify (host task) */

static int64_t _now_ms(void) {
  return esp_timer_get_time() / CFG_BLE_US_PER_MS;
}

static void _notify_now(int idx) {
  notify_state[idx].last_ms = _now_ms();
  /* Unconditional: bonded but disconnected subscribers get their value_changed flag persisted. */
  ble_gatts_chr_updated(val_handles[idx]);
}

static void _notify_event_cb(struct ble_npl_event* ev) {
  const int idx = (int)(intptr_t)ble_npl_event_get_arg(ev);
  atomic_store(&notify_state[idx].pending, false);

  const int64_t elapsed = _now_ms() - notify_state[idx].last_ms;
  if (elapsed >= CFG_BLE_NOTIFY_MIN_INTERVAL_MS) {
    _notify_now(idx);
  } else if (!ble_npl_callout_is_active(&notify_state[idx].callout)) {
    /* Last value wins: the callout encodes the latest snapshot when it fires. */
    ble_npl_callout_reset(&notify_state[idx].callout,
                          ble_npl_time_ms_to_ticks32(
                              (uint32_t)(CFG_BLE_NOTIFY_MIN_INTERVAL_MS - elapsed)));
  }
}

static void _notify_callout_cb(struct ble_npl_event* ev) {
  _notify_now((int)(intptr_t)ble_npl_event_get_arg(ev));
}

/** device_status subscriber: any task, non-blocking, posts to the host task. */
static void _on_status_changed(uint32_t mask, void* ctx) {
  (void)ctx;
  for (int i = 0; i < NOTIFIABLE_COUNT; i++) {
    if (!(mask & notify_field_mask[i])) continue;
    if (!atomic_exchange(&notify_state[i].pending, true)) {
      ble_npl_eventq_put(nimble_port_get_dflt_eventq(), &notify_state[i].event);
    }
  }
}

/** Advertising and GAP */

static void _adv_retry_cb(struct ble_npl_event* ev) {
  (void)ev;
  if (addr_ready) {
    _start_advertising();
  } else {
    _on_sync(); /* redo the address setup that failed */
  }
}

static void _schedule_adv_retry(void) {
  ble_npl_callout_reset(&adv_retry_callout, ble_npl_time_ms_to_ticks32(CFG_BLE_ADV_RETRY_MS));
}

static void _start_advertising(void) {
  if (ble_gap_adv_active()) {
    return;
  }
  struct ble_hs_adv_fields fields;
  memset(&fields, 0, sizeof(fields));
  fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
  fields.uuids16 = &adv_battery_uuid;
  fields.num_uuids16 = 1;
  fields.uuids16_is_complete = 1;
  int rc = ble_gap_adv_set_fields(&fields);
  if (rc != 0) {
    ESP_LOGE(TAG, "adv_set_fields failed: %d", rc);
    _schedule_adv_retry();
    return;
  }

  struct ble_hs_adv_fields rsp;
  memset(&rsp, 0, sizeof(rsp));
  rsp.name = (const uint8_t*)device_name;
  rsp.name_len = (uint8_t)strlen(device_name);
  rsp.name_is_complete = 1;
  rc = ble_gap_adv_rsp_set_fields(&rsp);
  if (rc != 0) {
    ESP_LOGE(TAG, "adv_rsp_set_fields failed: %d", rc);
    _schedule_adv_retry();
    return;
  }

  struct ble_gap_adv_params params;
  memset(&params, 0, sizeof(params));
  params.conn_mode = BLE_GAP_CONN_MODE_UND;
  params.disc_mode = BLE_GAP_DISC_MODE_GEN;
  params.itvl_min = ADV_UNITS(CFG_BLE_ADV_INTERVAL_MIN_MS);
  params.itvl_max = ADV_UNITS(CFG_BLE_ADV_INTERVAL_MAX_MS);
  rc = ble_gap_adv_start(own_addr_type, NULL, BLE_HS_FOREVER, &params, _gap_event, NULL);
  if (rc != 0 && rc != BLE_HS_EALREADY) {
    ESP_LOGE(TAG, "adv_start failed: %d, retrying", rc);
    _schedule_adv_retry();
    return;
  }
  ble_npl_callout_stop(&adv_retry_callout);
  ESP_LOGI(TAG, "advertising as %s", device_name);
}

static int _gap_event(struct ble_gap_event* event, void* arg) {
  (void)arg;
  struct ble_gap_conn_desc desc;

  switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
      ESP_LOGI(TAG, "connect status=%d handle=%u", event->connect.status,
               (unsigned)event->connect.conn_handle);
      if (event->connect.status == 0) {
        conn_handle = event->connect.conn_handle;
        _clear_cache();
      } else {
        _start_advertising();
      }
      return 0;

    case BLE_GAP_EVENT_DISCONNECT:
      ESP_LOGI(TAG, "disconnect reason=%d", event->disconnect.reason);
      conn_handle = BLE_NO_CONN;
      _clear_cache();
      _log_heap("disconnect");
      _start_advertising();
      return 0;

    case BLE_GAP_EVENT_ADV_COMPLETE:
      ESP_LOGI(TAG, "advertising complete, restarting");
      _start_advertising();
      return 0;

    case BLE_GAP_EVENT_ENC_CHANGE:
      ESP_LOGI(TAG, "encryption change status=%d", event->enc_change.status);
      if (event->enc_change.status == 0) {
        if (ble_gap_conn_find(event->enc_change.conn_handle, &desc) == 0) {
          ESP_LOGI(TAG, "link encrypted=%d bonded=%d", desc.sec_state.encrypted,
                   desc.sec_state.bonded);
        }
        _log_heap("encrypted");
      } else {
        /* Pairing failed: drop the connection, advertising resumes on disconnect. */
        ble_gap_terminate(event->enc_change.conn_handle, BLE_ERR_REM_USER_CONN_TERM);
      }
      return 0;

    case BLE_GAP_EVENT_SUBSCRIBE:
      ESP_LOGI(TAG, "subscribe attr=%u notify=%d", (unsigned)event->subscribe.attr_handle,
               event->subscribe.cur_notify);
      return 0;

    case BLE_GAP_EVENT_MTU:
      ESP_LOGI(TAG, "mtu update: %u", (unsigned)event->mtu.value);
      return 0;

    case BLE_GAP_EVENT_REPEAT_PAIRING:
      /* The phone forgot the bond but we still have it: delete and retry. */
      ESP_LOGW(TAG, "repeat pairing, deleting the stale bond");
      if (ble_gap_conn_find(event->repeat_pairing.conn_handle, &desc) == 0) {
        ble_store_util_delete_peer(&desc.peer_id_addr);
      }
      return BLE_GAP_REPEAT_PAIRING_RETRY;

    default:
      return 0;
  }
}

static void _on_sync(void) {
  int rc = ble_hs_util_ensure_addr(0);
  if (rc == 0) {
    rc = ble_hs_id_infer_auto(0, &own_addr_type);
  }
  if (rc != 0) {
    ESP_LOGE(TAG, "address setup failed: %d, retrying", rc);
    _schedule_adv_retry();
    return;
  }
  addr_ready = true;

  uint8_t mac[CFG_BLE_MAC_LEN] = {0};
  esp_read_mac(mac, ESP_MAC_BT);
  snprintf(device_name, sizeof(device_name), "%s%02X%02X", CFG_BLE_DEVICE_NAME_PREFIX,
           mac[CFG_BLE_MAC_NAME_HI_IDX], mac[CFG_BLE_MAC_NAME_LO_IDX]);
  ble_svc_gap_device_name_set(device_name);
  _start_advertising();
}

static void _on_reset(int reason) {
  ESP_LOGW(TAG, "host reset, reason=%d", reason);
}

static void _host_task(void* param) {
  (void)param;
  nimble_port_run();
  nimble_port_freertos_deinit();
}

/** GATT table */

#define CHR_READ_ENC (BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC)
#define CHR_NOTIFY_ENC (BLE_GATT_CHR_F_NOTIFY | BLE_GATT_CHR_F_NOTIFY_INDICATE_ENC)

#define DIS_CHR(uuid16, id)                                              \
  {.uuid = BLE_UUID16_DECLARE(uuid16), .access_cb = _access_cb,          \
   .arg = (void*)(uintptr_t)(id), .flags = BLE_GATT_CHR_F_READ}

static const struct ble_gatt_svc_def gatt_svcs[] = {
  {
    .type = BLE_GATT_SVC_TYPE_PRIMARY,
    .uuid = BLE_UUID16_DECLARE(CFG_BLE_UUID16_SVC_BATTERY),
    .characteristics = (struct ble_gatt_chr_def[]){
      {.uuid = BLE_UUID16_DECLARE(CFG_BLE_UUID16_CHR_BATTERY_LEVEL),
       .access_cb = _access_cb,
       .arg = (void*)(uintptr_t)CHR_BATTERY,
       .flags = CHR_READ_ENC | CHR_NOTIFY_ENC,
       .val_handle = &val_handles[CHR_BATTERY]},
      {0},
    },
  },
  {
    .type = BLE_GATT_SVC_TYPE_PRIMARY,
    .uuid = BLE_UUID16_DECLARE(CFG_BLE_UUID16_SVC_DEVICE_INFO),
    .characteristics = (struct ble_gatt_chr_def[]){
      DIS_CHR(CFG_BLE_UUID16_CHR_MANUFACTURER, CHR_DIS_MANUFACTURER),
      DIS_CHR(CFG_BLE_UUID16_CHR_MODEL_NUMBER, CHR_DIS_MODEL),
      DIS_CHR(CFG_BLE_UUID16_CHR_HW_REVISION, CHR_DIS_HW_REV),
      DIS_CHR(CFG_BLE_UUID16_CHR_FW_REVISION, CHR_DIS_FW_REV),
      DIS_CHR(CFG_BLE_UUID16_CHR_SW_REVISION, CHR_DIS_SW_REV),
      {0},
    },
  },
  {
    .type = BLE_GATT_SVC_TYPE_PRIMARY,
    .uuid = &svc_uuid.u,
    .characteristics = (struct ble_gatt_chr_def[]){
      {.uuid = &chr_image_uuid.u,
       .access_cb = _access_cb,
       .arg = (void*)(uintptr_t)CHR_IMAGE,
       .flags = CHR_READ_ENC | CHR_NOTIFY_ENC,
       .val_handle = &val_handles[CHR_IMAGE]},
      {.uuid = &chr_hw_uuid.u,
       .access_cb = _access_cb,
       .arg = (void*)(uintptr_t)CHR_HW,
       .flags = CHR_READ_ENC | CHR_NOTIFY_ENC,
       .val_handle = &val_handles[CHR_HW]},
      {.uuid = &chr_build_uuid.u,
       .access_cb = _access_cb,
       .arg = (void*)(uintptr_t)CHR_BUILD,
       .flags = CHR_READ_ENC,
       .val_handle = &val_handles[CHR_BUILD]},
      {0},
    },
  },
  {0},
};

static esp_err_t _init_nvs(void) {
  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_LOGW(TAG, "NVS needs erase (%s), erasing once", esp_err_to_name(err));
    if (nvs_flash_erase() != ESP_OK) return ESP_FAIL;
    err = nvs_flash_init();
  }
  return err == ESP_OK ? ESP_OK : ESP_FAIL;
}

static void _init_notify_state(void) {
  struct ble_npl_eventq* evq = nimble_port_get_dflt_eventq();
  for (int i = 0; i < NOTIFIABLE_COUNT; i++) {
    atomic_init(&notify_state[i].pending, false);
    notify_state[i].last_ms = -CFG_BLE_NOTIFY_MIN_INTERVAL_MS;
    ble_npl_event_init(&notify_state[i].event, _notify_event_cb, (void*)(intptr_t)i);
    ble_npl_callout_init(&notify_state[i].callout, evq, _notify_callout_cb,
                         (void*)(intptr_t)i);
  }
  ble_npl_callout_init(&adv_retry_callout, evq, _adv_retry_cb, NULL);
}

/** Public functions */

esp_err_t ble_service_start(void) {
  if (_init_nvs() != ESP_OK) {
    ESP_LOGE(TAG, "NVS init failed, BLE disabled");
    return ESP_FAIL;
  }

  _log_heap("before init");
  if (nimble_port_init() != ESP_OK) {
    ESP_LOGE(TAG, "nimble_port_init failed, BLE disabled");
    return ESP_FAIL;
  }

  ble_hs_cfg.sync_cb = _on_sync;
  ble_hs_cfg.reset_cb = _on_reset;
  ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
  ble_hs_cfg.sm_io_cap = CFG_BLE_SM_IO_CAP;
  ble_hs_cfg.sm_bonding = CFG_BLE_SM_BONDING;
  ble_hs_cfg.sm_mitm = CFG_BLE_SM_MITM;
  ble_hs_cfg.sm_sc = CFG_BLE_SM_SC;
  ble_hs_cfg.sm_our_key_dist = CFG_BLE_SM_KEY_DIST;
  ble_hs_cfg.sm_their_key_dist = CFG_BLE_SM_KEY_DIST;

  ble_att_set_preferred_mtu(CFG_BLE_PREFERRED_MTU);
  _init_notify_state();

  ble_svc_gap_init();
  ble_svc_gatt_init();
  int rc = ble_gatts_count_cfg(gatt_svcs);
  if (rc == 0) {
    rc = ble_gatts_add_svcs(gatt_svcs);
  }
  if (rc != 0) {
    ESP_LOGE(TAG, "GATT table setup failed: %d, BLE disabled", rc);
    nimble_port_deinit();
    return ESP_FAIL;
  }

  ble_store_config_init();
  device_status_register_cb(_on_status_changed, NULL);
  nimble_port_freertos_init(_host_task);
  _log_heap("after init");
  return ESP_OK;
}

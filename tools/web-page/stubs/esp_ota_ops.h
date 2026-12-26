#pragma once
typedef int esp_ota_img_states_t;
enum { ESP_OK, ESP_OTA_IMG_PENDING_VERIFY };
inline const void *esp_ota_get_running_partition() { return nullptr; }
inline int esp_ota_get_state_partition(const void *, int *) { return 1; }
inline int esp_ota_mark_app_valid_cancel_rollback() { return ESP_OK; }

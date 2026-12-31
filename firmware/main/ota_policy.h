#pragma once
#include <stdbool.h>
#include <stdint.h>
#define OTA_UPLOAD_LIMIT_MS 180000U
#define OTA_NO_PROGRESS_MS 15000U
#define OTA_IDLE_LIMIT_MS 600000U
#define OTA_REBOOT_DELAY_MS 1600U
bool ota_upload_expired(uint32_t start,uint32_t progress,uint32_t now);
bool ota_idle_expired(uint32_t last,uint32_t now);
bool ota_reboot_due(uint32_t requested,uint32_t now);
typedef enum { OTA_HANDOFF_OK, OTA_HANDOFF_SAVE_FAILED, OTA_HANDOFF_DISPLAY_FAILED, OTA_HANDOFF_WIFI_FAILED } ota_handoff_result_t;
ota_handoff_result_t ota_handoff(bool (*save)(void),bool (*blank)(void),bool (*wifi)(void));

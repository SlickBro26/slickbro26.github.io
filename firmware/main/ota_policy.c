#include "ota_policy.h"
bool ota_upload_expired(uint32_t start,uint32_t progress,uint32_t now) {
    return now-start>=OTA_UPLOAD_LIMIT_MS || now-progress>=OTA_NO_PROGRESS_MS;
}
bool ota_idle_expired(uint32_t last,uint32_t now){return now-last>=OTA_IDLE_LIMIT_MS;}
bool ota_reboot_due(uint32_t requested,uint32_t now){return now-requested>=OTA_REBOOT_DELAY_MS;}
ota_handoff_result_t ota_handoff(bool (*save)(void),bool (*blank)(void),bool (*wifi)(void)) {
    if(!save())return OTA_HANDOFF_SAVE_FAILED;
    if(!blank())return OTA_HANDOFF_DISPLAY_FAILED;
    if(!wifi())return OTA_HANDOFF_WIFI_FAILED;
    return OTA_HANDOFF_OK;
}

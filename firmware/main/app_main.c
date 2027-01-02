#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "bsp/display.h"
#include "bsp/esp32_s3_touch_amoled_1_75.h"
#include "dash_ui.h"
#include "ecu_data.h"
#include "can_interface.h"
#include "remote_io.h"
#include "gauge_config.h"
#include "page_fonts.h"
#include "dash_layout.h"
#include "dash_preferences.h"
#include "esp_app_desc.h"
#include "ble_config.h"
#include "wifi_ota.h"
#include "ota_policy.h"
#include "ota_credentials.h"
#include "settings_sync.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "dash_diag.h"
#include "dash_system_diag.h"

static const char *TAG = "dash";

static bool save_for_ota(void) {
    char password[OTA_PASSWORD_MAX+1];
    bool ok=settings_save_pending();
    return ok && ota_password_get(password);
}
static bool blank_for_ota(void){return dash_ui_suspend_for_ota()==ESP_OK;}
static bool start_ota_wifi(void){return wifi_ota_start()==ESP_OK;}

void app_main(void)
{
    ESP_LOGI(TAG, "Starting MegaSquirt AMOLED dash V%s", esp_app_get_description()->version);

    gauge_config_init();
    dash_diag_init();
    dash_diag_checkpoint(DASH_DIAG_SETTINGS,ESP_OK);
    dash_prefs_init();
    page_fonts_init();
    dash_layout_init();
    dash_layout_t initial_layout;dash_layout_get(&initial_layout);
    if(!dash_profiles_init(&initial_layout)){
        ESP_LOGE(TAG,"Channel profile migration/load failed");
        dash_diag_checkpoint(DASH_DIAG_SETTINGS,ESP_FAIL);
        wifi_ota_reject_running_image();return;
    }
    dash_system_diag_init();
    ecu_custom_load();
    ecu_data_init();
    dash_diag_checkpoint(DASH_DIAG_CAN,ESP_OK);
    esp_err_t can_err = can_interface_init();
    if (can_err != ESP_OK) ESP_LOGE(TAG, "CAN init failed: %s", esp_err_to_name(can_err));
    remote_io_init();
    dash_diag_checkpoint(DASH_DIAG_BLE,ESP_OK);
    ble_config_start();

    dash_diag_checkpoint(DASH_DIAG_DISPLAY,ESP_OK);
    lv_display_t *display = bsp_display_start();
    if (display == NULL) {
        ESP_LOGE(TAG, "Waveshare display/touch initialization failed");
        dash_diag_checkpoint(DASH_DIAG_DISPLAY,ESP_FAIL);
        wifi_ota_reject_running_image();return;
    }

    ESP_LOGI(TAG, "Display initialized: 466x466");
    dash_diag_checkpoint(DASH_DIAG_UI,ESP_OK);
    esp_err_t ui_err = dash_ui_create();
    if (ui_err != ESP_OK) {
        ESP_LOGE(TAG, "Dash startup failed: %s", esp_err_to_name(ui_err));
        dash_diag_checkpoint(DASH_DIAG_UI,ui_err);
        wifi_ota_reject_running_image();return;
    }
    /* Main-task-controlled splash timeout avoids a stalled LVGL timer. */
    vTaskDelay(pdMS_TO_TICKS(1500));
    dash_diag_checkpoint(DASH_DIAG_SPLASH_EXIT,ESP_OK);
    bool ready=false;
    for(unsigned i=0;i<3 && !ready;i++)ready=dash_ui_finish_splash();
    if(!ready){ESP_LOGE(TAG,"Splash transition failed");dash_diag_checkpoint(DASH_DIAG_SPLASH_EXIT,ESP_ERR_TIMEOUT);wifi_ota_reject_running_image();return;}
    dash_diag_checkpoint(DASH_DIAG_CONFIRM,ESP_OK);
    wifi_ota_confirm_running_image();
    dash_diag_finish();
    /* OTA is deliberately OFF at boot to preserve internal DMA memory. */

    /* LVGL's BSP adapter owns the LVGL task/tick. The app task only updates
       the data model; dash_ui_update() takes the BSP display lock. */
    uint32_t last_save_attempt=0,last_diag_sample=0;
    while (1) {
        if (dash_ui_take_ota_request()) {
            /* Reject new BLE operations and drain a callback already in flight. */
            ble_config_pause(true);
            for(unsigned i=0;i<20 && !ble_config_idle();i++)vTaskDelay(pdMS_TO_TICKS(10));
            ota_handoff_result_t result=ble_config_idle()?
                ota_handoff(save_for_ota,blank_for_ota,start_ota_wifi):OTA_HANDOFF_SAVE_FAILED;
            if(result==OTA_HANDOFF_OK){
                ESP_LOGW(TAG,"OTA mode active: http://192.168.4.1; auto-exit after inactivity");
                while(!wifi_ota_should_restart())vTaskDelay(pdMS_TO_TICKS(100));
                esp_restart();
            }else if(result==OTA_HANDOFF_WIFI_FAILED){
                ESP_LOGE(TAG,"OTA Wi-Fi startup failed; rebooting to restore dash");
                esp_restart();
            }else{
                ESP_LOGW(TAG,"OTA blocked (settings or display not ready): %d",(int)result);
                ble_config_pause(false);dash_ui_ota_abort();
            }
        }
        dash_ui_finish_splash();
        dash_ui_update();
        uint32_t now=(uint32_t)(esp_timer_get_time()/1000);
        if(now-last_diag_sample>=2000U){last_diag_sample=now;dash_system_diag_sample();}
        if(dash_startup_tick(now))settings_changed();
        if(now-last_save_attempt>=100U && (settings_status()!=SETTINGS_RETRY || now-last_save_attempt>=1000U)){
            last_save_attempt=now;settings_save_pending();
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

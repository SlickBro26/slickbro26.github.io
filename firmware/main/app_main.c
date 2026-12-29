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
#include "dash_preferences.h"
#include "esp_app_desc.h"
#include "ble_config.h"
#include "wifi_ota.h"

static const char *TAG = "dash";

void app_main(void)
{
    ESP_LOGI(TAG, "Starting MegaSquirt AMOLED dash V%s", esp_app_get_description()->version);

    gauge_config_init();
    dash_prefs_init();
    page_fonts_init();
    ecu_custom_load();
    ecu_data_init();
    esp_err_t can_err = can_interface_init();
    if (can_err != ESP_OK) ESP_LOGE(TAG, "CAN init failed: %s", esp_err_to_name(can_err));
    remote_io_init();
    ble_config_start();

    lv_display_t *display = bsp_display_start();
    if (display == NULL) {
        ESP_LOGE(TAG, "Waveshare display/touch initialization failed");
        return;
    }

    ESP_LOGI(TAG, "Display initialized: 466x466");
    esp_err_t ui_err = dash_ui_create();
    if (ui_err != ESP_OK) {
        ESP_LOGE(TAG, "Dash startup failed: %s", esp_err_to_name(ui_err));
        return;
    }
    /* Main-task-controlled splash timeout avoids a stalled LVGL timer. */
    vTaskDelay(pdMS_TO_TICKS(1500));
    dash_ui_finish_splash();
    wifi_ota_confirm_running_image();
    /* OTA is deliberately OFF at boot to preserve internal DMA memory. */

    /* LVGL's BSP adapter owns the LVGL task/tick. The app task only updates
       the data model; dash_ui_update() takes the BSP display lock. */
    while (1) {
        if (dash_ui_take_ota_request()) {
            page_fonts_save_pending();
            dash_prefs_save_pending();
            gauge_config_save();
            ESP_LOGW(TAG, "OTA requested: blanking display and suspending LVGL refresh");
            dash_ui_suspend_for_ota();
            vTaskDelay(pdMS_TO_TICKS(150));
            esp_err_t err = wifi_ota_start();
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "OTA Wi-Fi failed: %s; reboot to restore dash", esp_err_to_name(err));
                vTaskDelay(pdMS_TO_TICKS(1000));
                esp_restart();
            }
            ESP_LOGW(TAG, "OTA mode active: http://192.168.4.1; reboot to return to dash");
            /* Keep display refresh disabled until OTA completes or power cycles. */
            while (1) vTaskDelay(pdMS_TO_TICKS(1000));
        }
        dash_ui_finish_splash();
        dash_ui_update();
        page_fonts_save_pending();
        dash_prefs_save_pending();
        gauge_config_save();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

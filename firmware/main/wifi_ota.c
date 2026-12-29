#include "wifi_ota.h"
#include <string.h>
#include <stdio.h>
#include "esp_log.h"
#include "esp_check.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_ota_ops.h"
#include "esp_app_desc.h"
#include "esp_partition.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "wifi_ota";
/* Change this password before installing the gauge in a vehicle. */
#define DASH_AP_SSID "MicroSquirt-Dash-OTA"
#define DASH_AP_PASSWORD "ChangeDash2026!"
#define UPLOAD_BUFFER 4096

static const char page[] =
"<!doctype html><html lang='en'><head><meta charset='utf-8'>"
"<meta name='viewport' content='width=device-width,initial-scale=1'>"
"<title>MicroSquirt Dash OTA</title><style>"
"body{background:#0b111a;color:#e8f1f7;font:16px system-ui;margin:0;padding:24px}"
"main{max-width:560px;margin:35px auto}h1{color:#35c9e8}"
"section{background:#172332;padding:22px;border-radius:16px}"
"input,button{width:100%;box-sizing:border-box;margin-top:16px;padding:14px;font-size:16px}"
"button{background:#35c9e8;border:0;border-radius:9px;color:#07111a;font-weight:700}"
"button:disabled{opacity:.5}small{color:#abb9c6}#status{white-space:pre-wrap;overflow-wrap:anywhere}"
"</style></head><body><main><h1>MicroSquirt Dash</h1>"
"<section><h2>Firmware update</h2><p>Choose the <b>application .bin</b> produced by "
"<code>idf.py build</code>. Do not upload bootloader.bin or partition-table.bin.</p>"
"<input id='file' type='file' accept='.bin,application/octet-stream'>"
"<button id='send'>Upload firmware</button><p id='status'>Ready</p>"
"<p><a href='/reboot' style='color:#35c9e8'>Cancel OTA / reboot dash</a></p>"
"<small>Keep the dashboard powered and remain connected to its Wi-Fi until "
"the upload finishes. The display restarts after a successful update.</small></section></main>"
"<script>document.getElementById('send').onclick=async()=>{"
"const file=document.getElementById('file').files[0],s=document.getElementById('status'),"
"b=document.getElementById('send');if(!file){s.textContent='Select a .bin file first.';return;}"
"if(!file.name.endsWith('.bin')){s.textContent='Choose a .bin firmware file.';return;}"
"if(!confirm('Install '+file.name+' ('+Math.round(file.size/1024)+' KiB)?'))return;"
"b.disabled=true;s.textContent='Uploading. Do not disconnect power...';"
"try{const r=await fetch('/update',{method:'POST',headers:{'Content-Type':'application/octet-stream'},body:file});"
"const t=await r.text();s.textContent=t;if(!r.ok)throw Error(t);"
"}catch(e){s.textContent='Upload failed: '+e.message+'\\nCheck Wi-Fi and retry.';}"
"finally{b.disabled=false;}};</script></body></html>";

static esp_err_t index_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, page, HTTPD_RESP_USE_STRLEN);
}

static void reboot_task(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(1600));
    esp_restart();
}

static esp_err_t upload_handler(httpd_req_t *req)
{
    const esp_partition_t *partition = esp_ota_get_next_update_partition(NULL);
    if (!partition) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "No OTA partition");
        return ESP_FAIL;
    }
    if (req->content_len < 1024 || (size_t)req->content_len > partition->size) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid firmware size");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Firmware upload: %d bytes to %s", req->content_len, partition->label);
    esp_ota_handle_t handle = 0;
    esp_err_t err = esp_ota_begin(partition, OTA_SIZE_UNKNOWN, &handle);
    if (err != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OTA begin failed");
        return ESP_FAIL;
    }
    char buffer[UPLOAD_BUFFER];
    int remaining = req->content_len;
    while (remaining > 0) {
        int wanted = remaining < (int)sizeof(buffer) ? remaining : (int)sizeof(buffer);
        int n = httpd_req_recv(req, buffer, wanted);
        if (n == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (n <= 0) { err = ESP_FAIL; break; }
        err = esp_ota_write(handle, buffer, n);
        if (err != ESP_OK) break;
        remaining -= n;
    }
    if (err != ESP_OK || remaining != 0) {
        esp_ota_abort(handle);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Upload interrupted or flash write failed");
        return ESP_FAIL;
    }
    err = esp_ota_end(handle); /* validates application image */
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "OTA validation failed: %s", esp_err_to_name(err));
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid or incompatible application image");
        return ESP_FAIL;
    }
    err = esp_ota_set_boot_partition(partition);
    if (err != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Could not select new firmware");
        return ESP_FAIL;
    }
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_sendstr(req, "Firmware accepted. Dashboard restarting...");
    xTaskCreate(reboot_task, "ota_restart", 3072, NULL, 5, NULL);
    return ESP_OK;
}

static esp_err_t cancel_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_sendstr(req, "Restarting dashboard...");
    xTaskCreate(reboot_task, "ota_cancel", 3072, NULL, 5, NULL);
    return ESP_OK;
}

esp_err_t wifi_ota_start(void)
{
    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;
    if (!esp_netif_create_default_wifi_ap()) return ESP_FAIL;
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&cfg), TAG, "Wi-Fi init");
    wifi_config_t ap = {0};
    memcpy(ap.ap.ssid, DASH_AP_SSID, sizeof(DASH_AP_SSID));
    memcpy(ap.ap.password, DASH_AP_PASSWORD, sizeof(DASH_AP_PASSWORD));
    ap.ap.ssid_len = sizeof(DASH_AP_SSID) - 1;
    ap.ap.channel = 6;
    ap.ap.max_connection = 2;
    ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_AP), TAG, "Wi-Fi mode");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_AP, &ap), TAG, "Wi-Fi config");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "Wi-Fi start");
    httpd_config_t http_cfg = HTTPD_DEFAULT_CONFIG();
    http_cfg.stack_size = 8192;
    http_cfg.recv_wait_timeout = 15;
    http_cfg.send_wait_timeout = 15;
    httpd_handle_t server = NULL;
    ESP_RETURN_ON_ERROR(httpd_start(&server, &http_cfg), TAG, "HTTP server");
    httpd_uri_t index = {.uri = "/", .method = HTTP_GET, .handler = index_handler};
    httpd_uri_t update = {.uri = "/update", .method = HTTP_POST, .handler = upload_handler};
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &index), TAG, "Index handler");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &update), TAG, "OTA handler");
    httpd_uri_t cancel = {.uri = "/reboot", .method = HTTP_GET, .handler = cancel_handler};
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &cancel), TAG, "Reboot handler");
    ESP_LOGW(TAG, "OTA AP: %s | browse http://192.168.4.1", DASH_AP_SSID);
    return ESP_OK;
}

void wifi_ota_confirm_running_image(void)
{
#if CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    if (running && esp_ota_get_state_partition(running, &state) == ESP_OK &&
        state == ESP_OTA_IMG_PENDING_VERIFY) {
        ESP_ERROR_CHECK(esp_ota_mark_app_valid_cancel_rollback());
        ESP_LOGI(TAG, "OTA image confirmed after dashboard initialization");
    }
#endif
}

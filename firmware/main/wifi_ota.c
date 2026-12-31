#include "wifi_ota.h"
#include "dash_diag.h"
#include "ota_credentials.h"
#include "ota_policy.h"
#include "esp_timer.h"
#include <stdatomic.h>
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
#define DASH_AP_SSID "MicroSquirt-Dash-OTA"
#define UPLOAD_BUFFER 4096
enum { OTA_IDLE, OTA_UPLOAD, OTA_RESTART };
static atomic_int ota_state;
static atomic_uint last_activity,restart_at;
static uint32_t now_ms(void){return (uint32_t)(esp_timer_get_time()/1000);}
static void touch(void){atomic_store(&last_activity,now_ms());}
static void schedule_restart(void){atomic_store(&restart_at,now_ms());atomic_store(&ota_state,OTA_RESTART);}
bool wifi_ota_should_restart(void){
    uint32_t now=now_ms();
    if(atomic_load(&ota_state)==OTA_RESTART)return ota_reboot_due(atomic_load(&restart_at),now);
    int expected=OTA_IDLE;
    return ota_idle_expired(atomic_load(&last_activity),now) &&
        atomic_compare_exchange_strong(&ota_state,&expected,OTA_RESTART);
}
static bool authorized_request(httpd_req_t *req){
    char token[4]={0};
    /* A cross-origin HTML form cannot set this header; no CORS is enabled. */
    return httpd_req_get_hdr_value_str(req,"X-Dash-OTA",token,sizeof(token))==ESP_OK && strcmp(token,"1")==0;
}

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
"<p><button id='diagnostics'>Download Diagnostics</button></p>"
"<p><button id='cancel'>Cancel OTA / reboot dash</button></p>"
"<small>Keep the dashboard powered and remain connected to its Wi-Fi until "
"the upload finishes. The display restarts after a successful update.</small></section></main>"
"<script>document.getElementById('send').onclick=async()=>{"
"const file=document.getElementById('file').files[0],s=document.getElementById('status'),"
"b=document.getElementById('send');if(!file){s.textContent='Select a .bin file first.';return;}"
"if(!file.name.endsWith('.bin')){s.textContent='Choose a .bin firmware file.';return;}"
"if(!confirm('Install '+file.name+' ('+Math.round(file.size/1024)+' KiB)?'))return;"
"b.disabled=true;s.textContent='Uploading. Do not disconnect power...';"
"try{const r=await fetch('/update',{method:'POST',headers:{'Content-Type':'application/octet-stream','X-Dash-OTA':'1'},body:file});"
"const t=await r.text();s.textContent=t;if(!r.ok)throw Error(t);"
"}catch(e){s.textContent='Upload failed: '+e.message+'\\nCheck Wi-Fi and retry.';}"
"finally{b.disabled=false;}};"
"document.getElementById('diagnostics').onclick=async()=>{const s=document.getElementById('status');"
"try{const r=await fetch('/diagnostics',{method:'POST',headers:{'X-Dash-OTA':'1'}});"
"if(!r.ok)throw Error(await r.text());const u=URL.createObjectURL(await r.blob());"
"const a=document.createElement('a');a.href=u;a.download='m-gauge-diagnostics.txt';"
"document.body.appendChild(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(u),1000);"
"s.textContent='Diagnostics downloaded.';}catch(e){s.textContent='Diagnostics: '+e.message;}};"
"document.getElementById('cancel').onclick=async()=>{try{const r=await fetch('/reboot',{method:'POST',headers:{'X-Dash-OTA':'1'}});document.getElementById('status').textContent=await r.text()}catch(e){document.getElementById('status').textContent=e.message}};</script></body></html>";

static esp_err_t index_handler(httpd_req_t *req)
{
    touch();
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, page, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t diagnostic_chunk(void *ctx,const char *line) {
    return httpd_resp_send_chunk((httpd_req_t *)ctx,line,HTTPD_RESP_USE_STRLEN);
}
static esp_err_t diagnostics_handler(httpd_req_t *req) {
    if(!authorized_request(req) || atomic_load(&ota_state)!=OTA_IDLE){
        httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Diagnostics request rejected");
        return ESP_FAIL;
    }
    touch();
    httpd_resp_set_type(req,"text/plain; charset=utf-8");
    httpd_resp_set_hdr(req,"Cache-Control","no-store");
    httpd_resp_set_hdr(req,"Content-Disposition","attachment; filename=m-gauge-diagnostics.txt");
    esp_err_t err=dash_diag_report(diagnostic_chunk,req);
    return err==ESP_OK?httpd_resp_send_chunk(req,NULL,0):err;
}

static esp_err_t upload_image(httpd_req_t *req)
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
    ESP_LOGI(TAG, "Firmware upload: %zu bytes to %s", (size_t)req->content_len, partition->label);
    esp_ota_handle_t handle = 0;
    esp_err_t err = esp_ota_begin(partition, (size_t)req->content_len, &handle);
    if (err != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OTA begin failed");
        return ESP_FAIL;
    }
    char buffer[UPLOAD_BUFFER];
    int remaining = (int)req->content_len;
    uint32_t start=now_ms(),progress=start;
    while (remaining > 0) {
        if(ota_upload_expired(start,progress,now_ms())){err=ESP_ERR_TIMEOUT;break;}
        int wanted = remaining < (int)sizeof(buffer) ? remaining : (int)sizeof(buffer);
        int n = httpd_req_recv(req, buffer, wanted);
        if (n == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (n <= 0) { err = ESP_FAIL; break; }
        if(ota_upload_expired(start,progress,now_ms())){err=ESP_ERR_TIMEOUT;break;}
        err = esp_ota_write(handle, buffer, n);
        if (err != ESP_OK) break;
        remaining -= n;
        progress=now_ms();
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
    schedule_restart();
    return ESP_OK;
}

static esp_err_t upload_handler(httpd_req_t *req){
    int expected=OTA_IDLE;
    if(!authorized_request(req) || !atomic_compare_exchange_strong(&ota_state,&expected,OTA_UPLOAD)){
        httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"OTA request rejected");return ESP_FAIL;
    }
    touch();
    esp_err_t err=upload_image(req);
    touch();expected=OTA_UPLOAD;atomic_compare_exchange_strong(&ota_state,&expected,OTA_IDLE);
    return err;
}
static esp_err_t cancel_handler(httpd_req_t *req)
{
    int expected=OTA_IDLE;
    if(!authorized_request(req) || !atomic_compare_exchange_strong(&ota_state,&expected,OTA_UPLOAD)){
        httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"OTA request rejected");return ESP_FAIL;
    }
    touch();
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_sendstr(req, "Restarting dashboard...");
    schedule_restart();
    return ESP_OK;
}

esp_err_t wifi_ota_start(void)
{
    char password[OTA_PASSWORD_MAX+1];
    if(!ota_password_get(password))return ESP_ERR_INVALID_STATE;
    atomic_store(&ota_state,OTA_IDLE);touch();
    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;
    if (!esp_netif_create_default_wifi_ap()) return ESP_FAIL;
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&cfg), TAG, "Wi-Fi init");
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG, "Wi-Fi storage");
    wifi_config_t ap = {0};
    memcpy(ap.ap.ssid, DASH_AP_SSID, sizeof(DASH_AP_SSID));
    memcpy(ap.ap.password,password,strlen(password));
    ap.ap.ssid_len = sizeof(DASH_AP_SSID) - 1;
    ap.ap.channel = 6;
    ap.ap.max_connection = 1;
    ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_AP), TAG, "Wi-Fi mode");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_AP, &ap), TAG, "Wi-Fi config");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "Wi-Fi start");
    httpd_config_t http_cfg = HTTPD_DEFAULT_CONFIG();
    http_cfg.stack_size = 8192;
    http_cfg.recv_wait_timeout = 5;
    http_cfg.send_wait_timeout = 15;
    httpd_handle_t server = NULL;
    ESP_RETURN_ON_ERROR(httpd_start(&server, &http_cfg), TAG, "HTTP server");
    httpd_uri_t index = {.uri = "/", .method = HTTP_GET, .handler = index_handler};
    httpd_uri_t update = {.uri = "/update", .method = HTTP_POST, .handler = upload_handler};
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &index), TAG, "Index handler");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &update), TAG, "OTA handler");
    httpd_uri_t diagnostics = {.uri = "/diagnostics", .method = HTTP_POST, .handler = diagnostics_handler};
    httpd_uri_t cancel = {.uri = "/reboot", .method = HTTP_POST, .handler = cancel_handler};
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &diagnostics), TAG, "Diagnostics handler");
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
        esp_err_t err=esp_ota_mark_app_valid_cancel_rollback();
        if(err==ESP_OK)ESP_LOGI(TAG,"OTA image confirmed after dashboard initialization");
        else {ESP_LOGE(TAG,"OTA confirmation failed: %s",esp_err_to_name(err));esp_restart();}
    }
#endif
}

void wifi_ota_reject_running_image(void) {
#if CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    const esp_partition_t *running=esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    if(running && esp_ota_get_state_partition(running,&state)==ESP_OK && state==ESP_OTA_IMG_PENDING_VERIFY){
        esp_err_t err=esp_ota_mark_app_invalid_rollback_and_reboot();
        ESP_LOGE(TAG,"OTA rollback failed: %s",esp_err_to_name(err));
    }
#endif
}

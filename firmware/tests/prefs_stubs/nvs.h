#pragma once
#include <stddef.h>
typedef int esp_err_t;
typedef int nvs_handle_t;
#define ESP_OK 0
#define ESP_ERR_NVS_NOT_FOUND 7
#define NVS_READONLY 0
#define NVS_READWRITE 1
esp_err_t nvs_open(const char *ns,int mode,nvs_handle_t *out);
esp_err_t nvs_get_blob(nvs_handle_t h,const char *key,void *out,size_t *n);
esp_err_t nvs_set_blob(nvs_handle_t h,const char *key,const void *in,size_t n);
esp_err_t nvs_commit(nvs_handle_t h);
void nvs_close(nvs_handle_t h);
#define ESP_ERR_NVS_NO_FREE_PAGES 1
#define ESP_ERR_NVS_NEW_VERSION_FOUND 2

static inline esp_err_t nvs_erase_key(nvs_handle_t h,const char *k){(void)h;(void)k;return ESP_ERR_NVS_NOT_FOUND;}

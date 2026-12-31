#pragma once
#include <stddef.h>
typedef int esp_err_t;
typedef int nvs_handle_t;
#define ESP_OK 0
#define ESP_ERR_NVS_NOT_FOUND 7
#define ESP_ERR_NVS_NO_FREE_PAGES 1
#define ESP_ERR_NVS_NEW_VERSION_FOUND 2
#define NVS_READONLY 0
#define NVS_READWRITE 1
static inline esp_err_t nvs_open(const char *n,int m,nvs_handle_t *h){(void)n;(void)m;(void)h;return -1;}
static inline esp_err_t nvs_get_blob(nvs_handle_t h,const char *k,void *p,size_t *n){(void)h;(void)k;(void)p;(void)n;return -1;}
static inline esp_err_t nvs_set_blob(nvs_handle_t h,const char *k,const void *p,size_t n){(void)h;(void)k;(void)p;(void)n;return -1;}
static inline esp_err_t nvs_commit(nvs_handle_t h){(void)h;return -1;}
static inline void nvs_close(nvs_handle_t h){(void)h;}

static inline esp_err_t nvs_erase_key(nvs_handle_t h,const char *k){(void)h;(void)k;return ESP_ERR_NVS_NOT_FOUND;}

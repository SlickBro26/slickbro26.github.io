#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define OTA_PASSWORD_MIN 12U
#define OTA_PASSWORD_MAX 63U
/* Initialize after BLE controller starts, before GATT access. */
void ota_credentials_init(void);
bool ota_password_valid(const uint8_t *p,size_t n);
bool ota_password_set(const uint8_t *p,size_t n);
bool ota_password_get(char out[OTA_PASSWORD_MAX+1]);
bool ota_credentials_save_pending(void);

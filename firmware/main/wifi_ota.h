#pragma once
#include "esp_err.h"

/* Starts password-protected Wi-Fi AP and local firmware upload page. */
esp_err_t wifi_ota_start(void);
/* Confirm the new image only after the dashboard has initialized. */
void wifi_ota_confirm_running_image(void);

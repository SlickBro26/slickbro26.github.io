#pragma once
#include "esp_err.h"
#include <stdbool.h>

/* Starts password-protected Wi-Fi AP and local firmware upload page. */
esp_err_t wifi_ota_start(void);
/* Confirm the new image only after the dashboard has initialized. */
void wifi_ota_confirm_running_image(void);
bool wifi_ota_should_restart(void);

void wifi_ota_reject_running_image(void);

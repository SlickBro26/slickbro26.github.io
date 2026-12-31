#pragma once

#include "esp_err.h"

esp_err_t dash_ui_create(void);
void dash_ui_update(void);

#include <stdbool.h>
bool dash_ui_take_ota_request(void);
void dash_ui_ota_abort(void);
esp_err_t dash_ui_suspend_for_ota(void);

bool dash_ui_finish_splash(void);

#pragma once

void dash_ui_create(void);
void dash_ui_update(void);

#include <stdbool.h>
bool dash_ui_take_ota_request(void);
void dash_ui_suspend_for_ota(void);

void dash_ui_finish_splash(void);

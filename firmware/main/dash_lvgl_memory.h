#pragma once
#include "esp_err.h"

/* Called under the BSP display lock after LVGL init, before creating templates.
 * The additional pool belongs to LVGL for the lifetime of this boot. */
esp_err_t dash_lvgl_extend_pool(void);

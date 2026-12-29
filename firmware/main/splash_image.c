#include "lvgl.h"
extern const unsigned char splash_rgb565_start[] asm("_binary_splash_rgb565_start");
const lv_image_dsc_t dash_splash_image = {
    .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565, .w = 466, .h = 466 },
    .data_size = 466u * 466u * 2u,
    .data = splash_rgb565_start,
};

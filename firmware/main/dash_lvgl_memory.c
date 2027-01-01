#include "dash_lvgl_memory.h"
#include "esp_heap_caps.h"
#include "lvgl.h"

#if LV_USE_STDLIB_MALLOC != LV_STDLIB_BUILTIN
#error "M-Gauge's PSRAM pool extension requires LVGL's builtin allocator"
#endif

/* The original 64 KiB pool remains internal. Do not take another 64 KiB
 * from the internal/DMA heap merely to accommodate more UI templates. */
#define DASH_LVGL_EXTRA_BYTES (64U * 1024U)
static lv_mem_pool_t added_pool;

esp_err_t dash_lvgl_extend_pool(void)
{
    if (added_pool) return ESP_OK;
    void *mem = heap_caps_malloc(DASH_LVGL_EXTRA_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!mem) return ESP_ERR_NO_MEM;
    added_pool = lv_mem_add_pool(mem, DASH_LVGL_EXTRA_BYTES);
    if (!added_pool) {
        heap_caps_free(mem);
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

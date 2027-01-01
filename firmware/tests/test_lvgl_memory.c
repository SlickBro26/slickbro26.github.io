#include "dash_lvgl_memory.h"
#include "esp_heap_caps.h"
#include "lvgl.h"
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
static bool fail_alloc, fail_pool;
static unsigned allocs, adds, frees;
static unsigned char psram[64U*1024U];
void *heap_caps_malloc(size_t n,uint32_t caps) {
    assert(n==sizeof(psram));
    assert(caps==(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    allocs++;
    return fail_alloc?NULL:psram;
}
void heap_caps_free(void *p) { assert(p==psram); frees++; }
lv_mem_pool_t lv_mem_add_pool(void *p,size_t n) {
    assert(p==psram && n==sizeof(psram)); adds++;
    return fail_pool?NULL:p;
}
int main(void) {
    fail_alloc=true;
    assert(dash_lvgl_extend_pool()==ESP_ERR_NO_MEM);
    assert(allocs==1 && adds==0 && frees==0);
    fail_alloc=false;fail_pool=true;
    assert(dash_lvgl_extend_pool()==ESP_ERR_NO_MEM);
    assert(allocs==2 && adds==1 && frees==1);
    fail_pool=false;
    assert(dash_lvgl_extend_pool()==ESP_OK);
    assert(dash_lvgl_extend_pool()==ESP_OK);
    assert(allocs==3 && adds==2 && frees==1);
    puts("LVGL PSRAM pool: allocation failures, no internal fallback, retry and idempotence pass.");
    return 0;
}

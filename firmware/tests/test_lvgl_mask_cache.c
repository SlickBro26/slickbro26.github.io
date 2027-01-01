/* Compile against the original or patched LVGL cache and circle calculator. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define LV_DRAW_SW_CIRCLE_CACHE_SIZE 4
#define LV_MIN(a,b) ((a)<(b)?(a):(b))
#define CIRCLE_CACHE_AGING(life, r) life = LV_MIN(life + (r < 16 ? 1 : (r >> 4)), 1000)
#define LV_ASSERT assert
#define LV_ASSERT_MSG(condition, message) assert(condition)
/* Simulate the production allocation error path without stopping on asserts. */
#define LV_ASSERT_MALLOC(p) ((void)(p))
#define LV_LOG_WARN(...) ((void)0)
#define lv_free free
typedef uint8_t lv_opa_t;
typedef enum { LV_RESULT_INVALID, LV_RESULT_OK } lv_result_t;
typedef struct { int32_t x, y; } lv_point_t;
typedef struct {
    uint8_t *buf;
    lv_opa_t *cir_opa;
    uint16_t *x_start_on_y, *opa_start_on_y;
    int32_t life;
    uint32_t used_cnt;
    int32_t radius;
} lv_draw_sw_mask_radius_circle_dsc_t;
static lv_draw_sw_mask_radius_circle_dsc_t _circle_cache[LV_DRAW_SW_CIRCLE_CACHE_SIZE];
static int circle_cache_mutex;
static void lv_mutex_lock(int *m) { assert(!*m); *m=1; }
static void lv_mutex_unlock(int *m) { assert(*m); *m=0; }
static int fail_realloc, fail_points;
static unsigned realloc_calls;
static void *lv_realloc(void *p, size_t n) {
    realloc_calls++;
    return fail_realloc ? NULL : realloc(p,n);
}
static void *lv_malloc_zeroed(size_t n) {
    return fail_points ? NULL : calloc(1,n);
}
static inline void init_mask_radius_cache(lv_draw_sw_mask_radius_circle_dsc_t *circle, bool cached);
#include "mask_cache.inc"

int main(int argc, char **argv)
{
    assert(argc==2);
    /* Keep three caches referenced, force reuse of the large fourth one. */
    assert(acquire_mask_radius_from_cache(10));
    assert(acquire_mask_radius_from_cache(20));
    assert(acquire_mask_radius_from_cache(30));
    lv_draw_sw_mask_radius_circle_dsc_t *old=acquire_mask_radius_from_cache(210);
    assert(old && old->used_cnt==1);
    old->used_cnt=0;
    fail_realloc=strcmp(argv[1],"realloc")==0;
    fail_points=strcmp(argv[1],"points")==0;
    assert(fail_realloc || fail_points);
    assert(acquire_mask_radius_from_cache(200)==NULL);
    /* On unpatched LVGL the next request finds the poisoned entry by radius,
       skips allocation, and get_next_line can read through a null pointer.
       Detect that state without deliberately invoking undefined behavior. */
    unsigned before=realloc_calls;
    fail_realloc=fail_points=0;
    lv_draw_sw_mask_radius_circle_dsc_t *next=acquire_mask_radius_from_cache(200);
    if(!next || realloc_calls==before || !next->opa_start_on_y || !next->x_start_on_y || !next->cir_opa) {
        fprintf(stderr,"reused poisoned cache entry after allocation failure\n");
        return 42;
    }
    assert(next->radius==200 && next->used_cnt==1);
    int32_t len, x;
    assert(get_next_line(next,132,&len,&x)!=NULL);
    assert(len>0 && x>=0 && x<200);
    assert(acquire_mask_radius_from_cache(200)==next);
    assert(next->used_cnt==2 && realloc_calls==before+1);
    for(unsigned i=0;i<LV_DRAW_SW_CIRCLE_CACHE_SIZE;i++) free(_circle_cache[i].buf);
    return 0;
}

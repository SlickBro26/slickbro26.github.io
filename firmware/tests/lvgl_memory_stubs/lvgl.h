#pragma once
#include <stddef.h>
#define LV_STDLIB_BUILTIN 0
#define LV_USE_STDLIB_MALLOC LV_STDLIB_BUILTIN
typedef void *lv_mem_pool_t;
lv_mem_pool_t lv_mem_add_pool(void *mem,size_t n);

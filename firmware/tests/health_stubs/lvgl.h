#pragma once
#include <stddef.h>
#include <stdint.h>
typedef struct { size_t total_size,free_size,free_biggest_size,max_used;uint8_t frag_pct;} lv_mem_monitor_t;
void lv_mem_monitor(lv_mem_monitor_t *m);

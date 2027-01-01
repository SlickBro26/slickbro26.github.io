#pragma once
#include "dash_layout.h"
#define DASH_SCREEN_CACHE_LIMIT 2
/* Existing screen IDs are bit positions. Never evict the currently displayed root. */
unsigned dash_screen_cache_count(unsigned mask);
int dash_screen_cache_victim(unsigned mask, int displayed, dash_view_t wanted);

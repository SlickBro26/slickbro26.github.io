#include "dash_screen_cache.h"
unsigned dash_screen_cache_count(unsigned mask) {
    unsigned count=0;
    for(unsigned i=0;i<DASH_VIEW_COUNT;i++)count+=(mask>>i)&1u;
    return count;
}
int dash_screen_cache_victim(unsigned mask,int displayed,dash_view_t wanted) {
    if((mask&(1u<<wanted)) || dash_screen_cache_count(mask)<DASH_SCREEN_CACHE_LIMIT)return -1;
    for(int i=0;i<DASH_VIEW_COUNT;i++)
        if(i!=displayed && (mask&(1u<<i)))return i;
    return -1;
}

#include "dash_screen_cache.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    /* Exercise all legal cache masks, displayed roots and next screen IDs. */
    for(unsigned mask=0;mask<(1u<<DASH_VIEW_COUNT);mask++){
        if(dash_screen_cache_count(mask)>2)continue;
        for(int active=-1;active<DASH_VIEW_COUNT;active++){
            if(active>=0&&!(mask&(1u<<active)))continue;
            for(unsigned wanted=0;wanted<DASH_VIEW_COUNT;wanted++){
                int victim=dash_screen_cache_victim(mask,active,(dash_view_t)wanted);
                unsigned next=mask;
                if(victim>=0){
                    assert(victim!=active&&victim!=(int)wanted&&(mask&(1u<<victim)));
                    next&=~(1u<<victim);
                }
                next|=1u<<wanted;
                assert(dash_screen_cache_count(next)<=2);
                assert(active<0||(next&(1u<<active)));
                if(mask&(1u<<wanted))assert(next==mask);
            }
        }
    }
    unsigned mask=1u<<DASH_VIEW_TWO;int active=DASH_VIEW_TWO,created=1,evicted=0;
    for(unsigned i=0;i<10000;i++){
        dash_view_t wanted=(dash_view_t)(i%DASH_VIEW_COUNT);
        int victim=dash_screen_cache_victim(mask,active,wanted);
        if(victim>=0){mask&=~(1u<<victim);evicted++;}
        if(!(mask&(1u<<wanted))){created++;mask|=1u<<wanted;}
        assert(dash_screen_cache_count(mask)<=2&&created-evicted==(int)dash_screen_cache_count(mask));
        active=wanted;
    }
    puts("RC3 cache policy: exhaustive state transitions and 10,000 switches; active root never evicted, maximum two templates.");
}

#include "dash_layout.h"
#include "page_fonts.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "nvs.h"

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static dash_layout_t state = {2,{2,4,2,2,2,2},{1,1,1,1}};
static bool dirty;

void dash_layout_defaults(dash_layout_t *out) {
    *out=(dash_layout_t){2,{2,4,2,2,2,2},{1,1,1,1}};
}
bool dash_layout_valid(const dash_layout_t *v) {
    if(!v || v->count<1 || v->count>DASH_MAX_GAUGE_PAGES)return false;
    for(unsigned i=0;i<DASH_MAX_GAUGE_PAGES;i++)
        if(v->gauges[i]<1 || v->gauges[i]>DASH_GAUGES_PER_PAGE)return false;
    for(unsigned i=0;i<DASH_MAX_GAUGE_PAGES-2;i++)
        if(v->extra_fonts[i]>=PAGE_FONT_LEVEL_COUNT)return false;
    return true;
}
int dash_layout_slot(unsigned page,unsigned pos) {
    if(page>=DASH_MAX_GAUGE_PAGES || pos>=DASH_GAUGES_PER_PAGE)return -1;
    if(page==0)return pos<2?(int)pos:(int)pos+4;
    if(page==1)return (int)pos+2;
    return (int)(page*DASH_GAUGES_PER_PAGE+pos);
}
bool dash_layout_visible(const dash_layout_t *v,unsigned slot) {
    if(!dash_layout_valid(v)||slot>=DASH_TOTAL_SLOTS)return false;
    for(unsigned p=0;p<v->count;p++)for(unsigned i=0;i<v->gauges[p];i++)
        if(dash_layout_slot(p,i)==(int)slot)return true;
    return false;
}
dash_view_t dash_layout_view(const dash_layout_t *v,unsigned page) {
    if(!dash_layout_valid(v))return DASH_VIEW_CONFIG;
    if(page==v->count)return DASH_VIEW_IO;
    if(page>=v->count+1u)return DASH_VIEW_CONFIG;
    static const dash_view_t views[]={DASH_VIEW_ONE,DASH_VIEW_TWO,DASH_VIEW_THREE,DASH_VIEW_FOUR};
    return views[v->gauges[page]-1u];
}
unsigned dash_layout_remap(const dash_layout_t *old,const dash_layout_t *next,unsigned active) {
    if(!dash_layout_valid(old)||!dash_layout_valid(next))return 0;
    if(active>=old->count+1u)return next->count+1u;
    if(active==old->count)return next->count;
    return active<next->count?active:next->count-1u;
}
unsigned dash_layout_next(const dash_layout_t *v,unsigned page,int direction) {
    if(!dash_layout_valid(v) || page>=v->count+2u)return 0;
    unsigned n=v->count+2u;
    return direction<0?(page+n-1u)%n:direction>0?(page+1u)%n:page;
}
static bool decode(const uint8_t *p,unsigned n,dash_layout_t *out) {
    if(!p||n!=DASH_LAYOUT_PACKET_LEN||p[0]!=DASH_LAYOUT_VERSION)return false;
    out->count=p[1];
    memcpy(out->gauges,p+2,sizeof(out->gauges));
    memcpy(out->extra_fonts,p+8,sizeof(out->extra_fonts));
    return dash_layout_valid(out);
}
static void encode(const dash_layout_t *v,uint8_t *p) {
    p[0]=DASH_LAYOUT_VERSION;p[1]=v->count;
    memcpy(p+2,v->gauges,sizeof(v->gauges));
    memcpy(p+8,v->extra_fonts,sizeof(v->extra_fonts));
}
void dash_layout_init(void) {
    dash_layout_t loaded;
    dash_layout_defaults(&loaded);
    uint8_t packet[DASH_LAYOUT_PACKET_LEN];nvs_handle_t h;
    if(nvs_open("dash_ui",NVS_READONLY,&h)==ESP_OK){
        size_t n=sizeof(packet);dash_layout_t candidate;
        if(nvs_get_blob(h,"layout_v1",packet,&n)==ESP_OK && n==sizeof(packet) &&
           decode(packet,(unsigned)n,&candidate))loaded=candidate;
        nvs_close(h);
    }
    portENTER_CRITICAL(&mux);state=loaded;dirty=false;portEXIT_CRITICAL(&mux);
}
void dash_layout_get(dash_layout_t *out) {
    portENTER_CRITICAL(&mux);*out=state;portEXIT_CRITICAL(&mux);
}
void dash_layout_pack(uint8_t *out) {
    dash_layout_t v;dash_layout_get(&v);encode(&v,out);
}
bool dash_layout_unpack(const uint8_t *packet,unsigned length) {
    dash_layout_t next;if(!decode(packet,length,&next))return false;
    portENTER_CRITICAL(&mux);
    if(state.count!=next.count || memcmp(state.gauges,next.gauges,sizeof(state.gauges)) ||
       memcmp(state.extra_fonts,next.extra_fonts,sizeof(state.extra_fonts))){
        state=next;dirty=true;
    }
    portEXIT_CRITICAL(&mux);return true;
}
bool dash_layout_save_pending(void) {
    uint8_t packet[DASH_LAYOUT_PACKET_LEN];
    portENTER_CRITICAL(&mux);
    bool pending=dirty;if(pending){encode(&state,packet);dirty=false;}
    portEXIT_CRITICAL(&mux);
    if(!pending)return true;
    nvs_handle_t h;bool ok=false;
    if(nvs_open("dash_ui",NVS_READWRITE,&h)==ESP_OK){
        ok=nvs_set_blob(h,"layout_v1",packet,sizeof(packet))==ESP_OK && nvs_commit(h)==ESP_OK;
        nvs_close(h);
    }
    if(!ok){portENTER_CRITICAL(&mux);dirty=true;portEXIT_CRITICAL(&mux);}
    return ok;
}

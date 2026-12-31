#include "dash_layout.h"
#include "page_fonts.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "nvs.h"

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static dash_layout_t state = {2,{2,4,2,2,2,2},{1,1,1,1}};
static bool dirty, fill_dirty;
static uint8_t fills[DASH_TOTAL_SLOTS];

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
    uint8_t packet[DASH_LAYOUT_PACKET_LEN], directions[DASH_TOTAL_SLOTS+1]={0};nvs_handle_t h;
    if(nvs_open("dash_ui",NVS_READONLY,&h)==ESP_OK){
        size_t n=sizeof(packet);dash_layout_t candidate;
        if(nvs_get_blob(h,"layout_v1",packet,&n)==ESP_OK && n==sizeof(packet) &&
           decode(packet,(unsigned)n,&candidate))loaded=candidate;
        n=sizeof(directions);
        bool valid=nvs_get_blob(h,"fill_v1",directions,&n)==ESP_OK && n==sizeof(directions) && directions[0]==1;
        for(unsigned i=1;i<sizeof(directions);i++)if(directions[i]>DASH_FILL_RIGHT)valid=false;
        if(!valid)memset(directions,0,sizeof(directions));
        nvs_close(h);
    }
    portENTER_CRITICAL(&mux);
    state=loaded;dirty=false;memcpy(fills,directions+1,sizeof(fills));fill_dirty=false;
    portEXIT_CRITICAL(&mux);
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

uint8_t dash_fill_get(unsigned slot) {
    if(slot>=DASH_TOTAL_SLOTS)return DASH_FILL_LEFT;
    portENTER_CRITICAL(&mux);uint8_t value=fills[slot];portEXIT_CRITICAL(&mux);
    return value;
}
void dash_fill_pack(unsigned slot,uint8_t *out) {
    out[0]=1;out[1]=(uint8_t)slot;out[2]=dash_fill_get(slot);
}
bool dash_fill_unpack(unsigned slot,const uint8_t *p,unsigned n) {
    if(!p || n!=DASH_FILL_PACKET_LEN || p[0]!=1 || slot>=DASH_TOTAL_SLOTS ||
       p[1]!=slot || p[2]>DASH_FILL_RIGHT)return false;
    portENTER_CRITICAL(&mux);
    if(fills[slot]!=p[2]){fills[slot]=p[2];fill_dirty=true;}
    portEXIT_CRITICAL(&mux);
    return true;
}
bool dash_fill_save_pending(void) {
    uint8_t p[DASH_TOTAL_SLOTS+1]={1};
    portENTER_CRITICAL(&mux);
    bool pending=fill_dirty;
    if(pending){memcpy(p+1,fills,sizeof(fills));fill_dirty=false;}
    portEXIT_CRITICAL(&mux);
    if(!pending)return true;
    nvs_handle_t h;bool ok=false;
    if(nvs_open("dash_ui",NVS_READWRITE,&h)==ESP_OK){
        ok=nvs_set_blob(h,"fill_v1",p,sizeof(p))==ESP_OK && nvs_commit(h)==ESP_OK;
        nvs_close(h);
    }
    if(!ok){portENTER_CRITICAL(&mux);fill_dirty=true;portEXIT_CRITICAL(&mux);}
    return ok;
}
/* LVGL clockwise fills left-to-right above the center, opposite below. */
bool dash_fill_arc_reverse(dash_view_t view,unsigned position,uint8_t direction) {
    bool lower=(view==DASH_VIEW_TWO && position==1)||(view==DASH_VIEW_THREE && position>0);
    return lower != (direction==DASH_FILL_RIGHT);
}

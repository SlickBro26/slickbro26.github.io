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
static uint8_t startup_mode,startup_fixed,startup_last,candidate=255;
static uint32_t candidate_since;
static bool startup_dirty;
static bool startup_valid(const uint8_t *p,unsigned n){
    return p&&n==DASH_STARTUP_PACKET_LEN&&p[0]==1&&p[1]==DASH_STARTUP_KIND&&p[2]==0&&
        p[3]<=1&&p[4]<DASH_MAX_GAUGE_PAGES&&p[5]<DASH_MAX_GAUGE_PAGES;
}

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
    uint8_t packet[DASH_LAYOUT_PACKET_LEN], directions[DASH_TOTAL_SLOTS+1]={0},boot[DASH_STARTUP_PACKET_LEN]={1,DASH_STARTUP_KIND,0,0,0,0};nvs_handle_t h;
    if(nvs_open("dash_ui",NVS_READONLY,&h)==ESP_OK){
        size_t n=sizeof(packet);dash_layout_t candidate;
        if(nvs_get_blob(h,"layout_v1",packet,&n)==ESP_OK && n==sizeof(packet) &&
           decode(packet,(unsigned)n,&candidate))loaded=candidate;
        n=sizeof(directions);
        bool valid=nvs_get_blob(h,"fill_v1",directions,&n)==ESP_OK && n==sizeof(directions) && directions[0]==1;
        for(unsigned i=1;i<sizeof(directions);i++)if(directions[i]>DASH_FILL_RIGHT)valid=false;
        if(!valid)memset(directions,0,sizeof(directions));
        n=sizeof(boot);
        if(nvs_get_blob(h,"startup_v1",boot,&n)!=ESP_OK||!startup_valid(boot,(unsigned)n))
            boot[3]=boot[4]=boot[5]=0;
        nvs_close(h);
    }
    portENTER_CRITICAL(&mux);
    state=loaded;dirty=false;memcpy(fills,directions+1,sizeof(fills));fill_dirty=false;
    startup_mode=boot[3];startup_fixed=boot[4];startup_last=boot[5];candidate=255;startup_dirty=false;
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

unsigned dash_startup_page(void){
    portENTER_CRITICAL(&mux);unsigned page=startup_mode?startup_last:startup_fixed;
    if(page>=state.count)page=0;
    portEXIT_CRITICAL(&mux);return page;
}
void dash_startup_pack(uint8_t *p){
    portENTER_CRITICAL(&mux);p[0]=1;p[1]=DASH_STARTUP_KIND;p[2]=0;p[3]=startup_mode;p[4]=startup_fixed;p[5]=startup_last;portEXIT_CRITICAL(&mux);
}
bool dash_startup_unpack(const uint8_t *p,unsigned n){
    if(!startup_valid(p,n))return false;
    portENTER_CRITICAL(&mux);
    if(startup_mode!=p[3]||startup_fixed!=p[4]||startup_last!=p[5]){
        startup_mode=p[3];startup_fixed=p[4];startup_last=p[5];startup_dirty=true;candidate=255;
    }
    portEXIT_CRITICAL(&mux);return true;
}
void dash_startup_observe(unsigned page,uint32_t now){
    portENTER_CRITICAL(&mux);
    uint8_t next=page<state.count?(uint8_t)page:255;
    if(next!=candidate){candidate=next;candidate_since=now;}
    portEXIT_CRITICAL(&mux);
}
bool dash_startup_tick(uint32_t now){
    portENTER_CRITICAL(&mux);
    bool changed=startup_mode&&candidate<state.count&&candidate!=startup_last&&now-candidate_since>=DASH_STARTUP_DWELL_MS;
    if(changed){startup_last=candidate;startup_dirty=true;}
    portEXIT_CRITICAL(&mux);return changed;
}
bool dash_startup_save_pending(void){
    uint8_t b[DASH_STARTUP_PACKET_LEN]={1,DASH_STARTUP_KIND,0};
    portENTER_CRITICAL(&mux);bool pending=startup_dirty;
    if(pending){b[3]=startup_mode;b[4]=startup_fixed;b[5]=startup_last;startup_dirty=false;}
    portEXIT_CRITICAL(&mux);
    if(!pending)return true;
    nvs_handle_t h;bool ok=false;
    if(nvs_open("dash_ui",NVS_READWRITE,&h)==ESP_OK){
        ok=nvs_set_blob(h,"startup_v1",b,sizeof(b))==ESP_OK&&nvs_commit(h)==ESP_OK;nvs_close(h);
    }
    if(!ok){portENTER_CRITICAL(&mux);startup_dirty=true;portEXIT_CRITICAL(&mux);}
    return ok;
}

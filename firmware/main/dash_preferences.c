#include "dash_preferences.h"
#include <string.h>
#include <math.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "nvs.h"

typedef struct { uint32_t rgb; char name[DASH_NAME_LEN]; } palette_entry_t;
typedef struct {
    gauge_prefs_t gauge[DASH_LEGACY_SLOTS];
    alarm_prefs_t alarm[DASH_LEGACY_SLOTS][2];
    char alias[GAUGE_CHANNEL_COUNT][DASH_NAME_LEN];
    palette_entry_t palette[DASH_PALETTE_MAX];
    uint8_t count;
    brightness_prefs_t brightness;
} preferences_t;
static preferences_t settings;
/* Journal is temporary and removed only after both unchanged legacy blobs commit.
 * Reuse the old static preferences save buffer; only six gauge configs are added. */
static struct { preferences_t prefs; gauge_config_t gauges[DASH_LEGACY_SLOTS]; } save_txn;
#define save_copy save_txn.prefs
static portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
static bool dirty;
typedef struct {
    gauge_config_t config;
    gauge_prefs_t gauge;
    alarm_prefs_t alarms[2];
} extra_slot_t;
static gauge_prefs_t extra_gauge[GAUGE_SLOTS-DASH_LEGACY_SLOTS];
static alarm_prefs_t extra_alarm[GAUGE_SLOTS-DASH_LEGACY_SLOTS][2];
static uint32_t extra_dirty;
static gauge_prefs_t *gauge_pref(unsigned slot) {
    return slot<DASH_LEGACY_SLOTS?&settings.gauge[slot]:&extra_gauge[slot-DASH_LEGACY_SLOTS];
}
static alarm_prefs_t *alarm_pref(unsigned slot) {
    return slot<DASH_LEGACY_SLOTS?settings.alarm[slot]:extra_alarm[slot-DASH_LEGACY_SLOTS];
}
static void mark_slot_dirty(unsigned slot) {
    if(slot<DASH_LEGACY_SLOTS)dirty=true;else extra_dirty|=1u<<slot;
}
static void extra_key(unsigned slot,char key[8]) {
    /* slot is bounded by the caller; fixed-size keys g06_v1 .. g23_v1. */
    memcpy(key,"g00_v1",7);key[1]=(char)('0'+slot/10);key[2]=(char)('0'+slot%10);
}
static const palette_entry_t initial_palette[]={
    {0x25C9E8,"Cyan"},{0xFF9B42,"Orange"},{0x43D18B,"Green"},{0xF05252,"Red"},
    {0xF2F6FA,"White"},{0x4285F4,"Blue"},{0xF5D45D,"Yellow"},{0x8795A4,"Gray"}};
static void defaults(preferences_t *s) {
    memset(s,0,sizeof(*s));
    for(unsigned i=0;i<DASH_LEGACY_SLOTS;i++) s->gauge[i].precision=255;
    memcpy(s->palette,initial_palette,sizeof(initial_palette));
    s->count=DASH_PALETTE_DEFAULT;
    s->brightness=(brightness_prefs_t){100,25,0};
}
static bool name_valid(const char *s) {
    for(unsigned i=0;i<DASH_NAME_LEN;i++) {
        unsigned char c=(unsigned char)s[i];
        if(!c) return true;
        if(c<32 || c>126) return false;
    }
    return false;
}
static bool gauge_valid(const gauge_prefs_t *g) {
    return g->smoothing<=95 && g->smoothing%5==0 &&
      (g->precision<=3 || g->precision==255) && g->placement<=UNIT_BESIDE && name_valid(g->name);
}
static bool alarm_valid(const alarm_prefs_t *a) {
    if(a->count>2 || a->use_or>1 || a->delay_ds>6000 || a->grace_ds>6000 ||
       !isfinite(a->hysteresis) || a->hysteresis<0 || a->hysteresis>1000000) return false;
    for(unsigned i=0;i<2;i++) if(a->condition[i].channel>=GAUGE_CHANNEL_COUNT ||
       a->condition[i].op>CMP_NE || !isfinite(a->condition[i].value) ||
       fabsf(a->condition[i].value)>1000000) return false;
    return true;
}
static bool brightness_valid(const brightness_prefs_t *b) {
    return b->day>=1 && b->day<=100 && b->night>=1 && b->night<=100 && b->active<=1;
}
static bool all_valid(const preferences_t *s) {
    if(s->count<DASH_PALETTE_DEFAULT || s->count>DASH_PALETTE_MAX || !brightness_valid(&s->brightness)) return false;
    for(unsigned i=0;i<DASH_LEGACY_SLOTS;i++) if(!gauge_valid(&s->gauge[i]) ||
      !alarm_valid(&s->alarm[i][0]) || !alarm_valid(&s->alarm[i][1])) return false;
    for(unsigned i=0;i<GAUGE_CHANNEL_COUNT;i++) if(!name_valid(s->alias[i])) return false;
    for(unsigned i=0;i<s->count;i++) if(s->palette[i].rgb>0xffffff || !name_valid(s->palette[i].name) || !s->palette[i].name[0]) return false;
    return true;
}
void dash_prefs_init(void) {
    defaults(&settings);
    memset(extra_gauge,0,sizeof(extra_gauge));memset(extra_alarm,0,sizeof(extra_alarm));
    extra_dirty=0;
    for(unsigned i=DASH_LEGACY_SLOTS;i<GAUGE_SLOTS;i++)gauge_pref(i)->precision=255;
    nvs_handle_t h;
    dirty=false;
    if(nvs_open("dash_prefs",NVS_READONLY,&h)==ESP_OK) {
        size_t n=sizeof(save_txn);
        if(nvs_get_blob(h,"cfg_tx_v1",&save_txn,&n)==ESP_OK && n==sizeof(save_txn) &&
           all_valid(&save_copy) && gauge_config_snapshot_valid(save_txn.gauges)){
            /* Replay the complete last intended edit instead of a mixed pair. */
            settings=save_copy;
            for(unsigned i=0;i<DASH_LEGACY_SLOTS;i++)gauge_config_set(i,&save_txn.gauges[i]);
            dirty=true;
        }else{
            n=sizeof(save_copy);
            if(nvs_get_blob(h,"prefs_v1",&save_copy,&n)==ESP_OK && n==sizeof(save_copy) && all_valid(&save_copy))
                settings=save_copy;
        }
        for(unsigned i=DASH_LEGACY_SLOTS;i<GAUGE_SLOTS;i++){
            char key[8];extra_key(i,key);extra_slot_t record;size_t n=sizeof(record);
            if(nvs_get_blob(h,key,&record,&n)==ESP_OK && n==sizeof(record) &&
               gauge_config_valid(&record.config) && gauge_valid(&record.gauge) &&
               alarm_valid(&record.alarms[0]) && alarm_valid(&record.alarms[1])){
                gauge_config_restore_extra(i,&record.config);*gauge_pref(i)=record.gauge;
                memcpy(alarm_pref(i),record.alarms,sizeof(record.alarms));
            }
        }
        nvs_close(h);
    }
}
static bool store_prefs(void) {
    nvs_handle_t h;
    bool ok=false;
    if(nvs_open("dash_prefs",NVS_READWRITE,&h)==ESP_OK) {
        ok=nvs_set_blob(h,"prefs_v1",&save_copy,sizeof(save_copy))==ESP_OK && nvs_commit(h)==ESP_OK;
        nvs_close(h);
    }
    return ok;
}
static void retry_prefs(void){portENTER_CRITICAL(&mux);dirty=true;portEXIT_CRITICAL(&mux);}
bool dash_prefs_save_pending(void) {
    portENTER_CRITICAL(&mux);
    bool pending=dirty;
    if(pending){save_copy=settings;dirty=false;}
    portEXIT_CRITICAL(&mux);
    if(!pending)return true;
    bool ok=store_prefs();if(!ok)retry_prefs();return ok;
}
static bool journal(bool write) {
    nvs_handle_t h;
    bool ok=false;
    if(nvs_open("dash_prefs",NVS_READWRITE,&h)==ESP_OK){
        esp_err_t err=write?nvs_set_blob(h,"cfg_tx_v1",&save_txn,sizeof(save_txn)):nvs_erase_key(h,"cfg_tx_v1");
        ok=(err==ESP_OK || (!write && err==ESP_ERR_NVS_NOT_FOUND)) && nvs_commit(h)==ESP_OK;
        nvs_close(h);
    }
    return ok;
}
static bool save_legacy_pending(void) {
    /* Same lock order as grouped write and rendering snapshot. Capture both
       under the preferences lock; NVS operations run outside all critical sections. */
    portENTER_CRITICAL(&mux);
    bool prefs=dirty;
    if(prefs){save_copy=settings;dirty=false;}
    bool gauges=gauge_config_take_snapshot(save_txn.gauges);
    portEXIT_CRITICAL(&mux);
    if(!prefs && !gauges)return true;
    if(prefs && gauges){
        if(journal(true) && gauge_config_store_snapshot(save_txn.gauges) &&
           store_prefs() && journal(false))return true;
        /* Keep the journal if any step failed. Retry with the latest snapshot. */
        gauge_config_retry();retry_prefs();return false;
    }
    if(gauges){bool ok=gauge_config_store_snapshot(save_txn.gauges);if(!ok)gauge_config_retry();return ok;}
    bool ok=store_prefs();if(!ok)retry_prefs();return ok;
}
static bool save_extra_pending(void) {
    bool ok=true;
    for(unsigned slot=DASH_LEGACY_SLOTS;slot<GAUGE_SLOTS;slot++){
        extra_slot_t record={0};
        portENTER_CRITICAL(&mux);
        bool pending=(extra_dirty&(1u<<slot))!=0;
        bool config_pending=gauge_config_take_extra(slot,&record.config);
        if(pending||config_pending){
            record.gauge=*gauge_pref(slot);
            memcpy(record.alarms,alarm_pref(slot),sizeof(record.alarms));
            extra_dirty&=~(1u<<slot);
        }
        portEXIT_CRITICAL(&mux);
        if(!pending&&!config_pending)continue;
        char key[8];extra_key(slot,key);nvs_handle_t h;bool saved=false;
        if(nvs_open("dash_prefs",NVS_READWRITE,&h)==ESP_OK){
            saved=nvs_set_blob(h,key,&record,sizeof(record))==ESP_OK && nvs_commit(h)==ESP_OK;
            nvs_close(h);
        }
        if(!saved){
            portENTER_CRITICAL(&mux);mark_slot_dirty(slot);gauge_config_retry_extra(slot);portEXIT_CRITICAL(&mux);
            ok=false;
        }
    }
    return ok;
}
bool dash_config_save_pending(void) {
    bool legacy=save_legacy_pending();
    bool extra=save_extra_pending();
    return legacy&&extra;
}
static void slot_prefs_locked(unsigned slot,unsigned ch,slot_prefs_t *out) {
    memset(out,0,sizeof(*out));
    if(slot>=GAUGE_SLOTS || ch>=GAUGE_CHANNEL_COUNT)return;
    out->gauge=*gauge_pref(slot);
    memcpy(out->alarm,alarm_pref(slot),sizeof(out->alarm));
    const char *name=out->gauge.name[0]?out->gauge.name:settings.alias[ch][0]?settings.alias[ch]:gauge_channels[ch].name;
    snprintf(out->title,sizeof(out->title),"%s",name);
}
void dash_prefs_slot(unsigned slot,unsigned ch,slot_prefs_t *out) {
    portENTER_CRITICAL(&mux);slot_prefs_locked(slot,ch,out);portEXIT_CRITICAL(&mux);
}
void dash_slot_snapshot(unsigned slot,gauge_config_t *cfg,slot_prefs_t *out) {
    if(slot>=GAUGE_SLOTS) return;
    portENTER_CRITICAL(&mux);
    gauge_config_get(slot,cfg);slot_prefs_locked(slot,cfg->channel,out);
    portEXIT_CRITICAL(&mux);
}
unsigned dash_palette_count(void) {
    portENTER_CRITICAL(&mux);unsigned n=settings.count;portEXIT_CRITICAL(&mux);return n?n:DASH_PALETTE_DEFAULT;
}
uint32_t dash_palette_rgb(unsigned i) {
    portENTER_CRITICAL(&mux);
    uint32_t rgb=i<settings.count?settings.palette[i].rgb:initial_palette[7].rgb;
    portEXIT_CRITICAL(&mux);return rgb;
}
void dash_brightness_get(brightness_prefs_t *out) {
    portENTER_CRITICAL(&mux);*out=settings.brightness;portEXIT_CRITICAL(&mux);
}
void dash_brightness_toggle(void) {
    portENTER_CRITICAL(&mux);settings.brightness.active^=1;dirty=true;portEXIT_CRITICAL(&mux);
}
static void unit_changed_locked(unsigned slot,const gauge_config_t *old,const gauge_config_t *next) {
    if(slot>=GAUGE_SLOTS || old->channel!=next->channel || old->alternate_unit==next->alternate_unit)return;
    gauge_config_t native=*next;native.alternate_unit=1;
    float scale=gauge_convert(&native,1)-gauge_convert(&native,0);
    if(!next->alternate_unit)scale=1/scale;
    for(unsigned i=0;i<2;i++)alarm_pref(slot)[i].hysteresis=fminf(1000000,alarm_pref(slot)[i].hysteresis*scale);
    mark_slot_dirty(slot);
}
void dash_prefs_unit_changed(unsigned slot,const gauge_config_t *old,const gauge_config_t *next) {
    portENTER_CRITICAL(&mux);unit_changed_locked(slot,old,next);portEXIT_CRITICAL(&mux);
}
void dash_prefs_reset_alarms(unsigned slot) {
    if(slot>=GAUGE_SLOTS)return;
    portENTER_CRITICAL(&mux);memset(alarm_pref(slot),0,2*sizeof(alarm_prefs_t));mark_slot_dirty(slot);portEXIT_CRITICAL(&mux);
}
void dash_config_edit_slot(unsigned slot,const gauge_config_t *next) {
    if(slot>=GAUGE_SLOTS || !next)return;
    portENTER_CRITICAL(&mux);
    gauge_config_t old;gauge_config_get(slot,&old);
    if(old.channel!=next->channel){memset(alarm_pref(slot),0,2*sizeof(alarm_prefs_t));mark_slot_dirty(slot);}
    else unit_changed_locked(slot,&old,next);
    gauge_config_set(slot,next);
    portEXIT_CRITICAL(&mux);
}
static unsigned packet_len(uint8_t kind,uint8_t index) {
    switch(kind){
    case PREF_GAUGE:return index<GAUGE_SLOTS?22:0;
    case PREF_ALARM:return index<GAUGE_SLOTS*2?25:0;
    case PREF_ALIAS:return index<GAUGE_CHANNEL_COUNT?19:0;
    case PREF_PALETTE:return index<DASH_PALETTE_MAX?22:0;
    case PREF_BRIGHTNESS:return index==0?6:0;
    default:return 0;
    }
}
static void put16(uint8_t *p,uint16_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static uint16_t get16(const uint8_t *p){return (uint16_t)(p[0]|p[1]<<8);}
static void putf(uint8_t *p,float f){memcpy(p,&f,4);}
static float getf(const uint8_t *p){float f;memcpy(&f,p,4);return f;}
unsigned dash_prefs_pack(uint8_t kind,uint8_t index,uint8_t *p) {
    unsigned n=packet_len(kind,index);if(!n||!p)return 0;
    memset(p,0,n);p[0]=1;p[1]=kind;p[2]=index;
    portENTER_CRITICAL(&mux);
    switch(kind){
    case PREF_GAUGE:{const gauge_prefs_t *g=gauge_pref(index);p[3]=g->smoothing;p[4]=g->precision;p[5]=g->placement;memcpy(p+6,g->name,DASH_NAME_LEN);break;}
    case PREF_ALARM:{const alarm_prefs_t *a=&alarm_pref(index/2)[index%2];p[3]=a->count;p[4]=a->use_or;
        put16(p+5,a->delay_ds);put16(p+7,a->grace_ds);putf(p+9,a->hysteresis);
        for(unsigned i=0;i<2;i++){p[13+6*i]=a->condition[i].channel;p[14+6*i]=a->condition[i].op;putf(p+15+6*i,a->condition[i].value);}break;}
    case PREF_ALIAS:memcpy(p+3,settings.alias[index],DASH_NAME_LEN);break;
    case PREF_PALETTE:if(index<settings.count){const palette_entry_t *e=&settings.palette[index];p[3]=(uint8_t)(e->rgb>>16);p[4]=(uint8_t)(e->rgb>>8);p[5]=(uint8_t)e->rgb;memcpy(p+6,e->name,DASH_NAME_LEN);}break;
    case PREF_BRIGHTNESS:p[3]=settings.brightness.day;p[4]=settings.brightness.night;p[5]=settings.brightness.active;break;
    }
    portEXIT_CRITICAL(&mux);return n;
}
static bool decode_gauge_pref(const uint8_t *p,gauge_prefs_t *out) {
    *out=(gauge_prefs_t){.smoothing=p[3],.precision=p[4],.placement=p[5]};
    memcpy(out->name,p+6,DASH_NAME_LEN);
    return gauge_valid(out);
}
static bool decode_alarm_pref(const uint8_t *p,alarm_prefs_t *out) {
    *out=(alarm_prefs_t){.count=p[3],.use_or=p[4],.delay_ds=get16(p+5),.grace_ds=get16(p+7),.hysteresis=getf(p+9)};
    for(unsigned i=0;i<2;i++)out->condition[i]=(alarm_condition_t){p[13+6*i],p[14+6*i],getf(p+15+6*i)};
    return alarm_valid(out);
}
bool dash_gauge_bundle_apply(unsigned slot,const gauge_config_t *cfg,const uint8_t *g,
                             const uint8_t *low,const uint8_t *high) {
    gauge_prefs_t gp; alarm_prefs_t a[2];
    if(slot>=GAUGE_SLOTS || !cfg || !g || !low || !high ||
       g[0]!=1 || g[1]!=PREF_GAUGE || g[2]!=slot ||
       low[0]!=1 || low[1]!=PREF_ALARM || low[2]!=slot*2 ||
       high[0]!=1 || high[1]!=PREF_ALARM || high[2]!=slot*2+1 ||
       !decode_gauge_pref(g,&gp) || !decode_alarm_pref(low,&a[0]) || !decode_alarm_pref(high,&a[1])) return false;
    /* Same lock order as dash_slot_snapshot. No NVS or LVGL in this section. */
    portENTER_CRITICAL(&mux);
    gauge_config_set(slot,cfg);
    *gauge_pref(slot)=gp;
    memcpy(alarm_pref(slot),a,sizeof(a));
    mark_slot_dirty(slot);
    portEXIT_CRITICAL(&mux);
    return true;
}
bool dash_prefs_unpack(const uint8_t *p,unsigned n) {
    if(!p || n<3 || p[0]!=1 || packet_len(p[1],p[2])!=n)return false;
    unsigned index=p[2];bool ok=false;
    switch(p[1]){
    case PREF_GAUGE:{gauge_prefs_t g;
        if(!decode_gauge_pref(p,&g))return false;
        portENTER_CRITICAL(&mux);*gauge_pref(index)=g;mark_slot_dirty(index);portEXIT_CRITICAL(&mux);return true;}
    case PREF_ALARM:{alarm_prefs_t a;
        if(!decode_alarm_pref(p,&a))return false;
        portENTER_CRITICAL(&mux);alarm_pref(index/2)[index%2]=a;mark_slot_dirty(index/2);portEXIT_CRITICAL(&mux);return true;}
    case PREF_ALIAS:if(!name_valid((const char*)p+3))return false;
        portENTER_CRITICAL(&mux);memcpy(settings.alias[index],p+3,DASH_NAME_LEN);dirty=true;portEXIT_CRITICAL(&mux);return true;
    case PREF_PALETTE:{palette_entry_t e={.rgb=(uint32_t)p[3]<<16|(uint32_t)p[4]<<8|p[5]};memcpy(e.name,p+6,DASH_NAME_LEN);if(!name_valid(e.name)||!e.name[0])return false;
        portENTER_CRITICAL(&mux);if(index<=settings.count && index<DASH_PALETTE_MAX){settings.palette[index]=e;if(index==settings.count)settings.count++;dirty=true;ok=true;}portEXIT_CRITICAL(&mux);return ok;}
    case PREF_BRIGHTNESS:{brightness_prefs_t b={p[3],p[4],p[5]};if(!brightness_valid(&b))return false;
        portENTER_CRITICAL(&mux);settings.brightness=b;dirty=true;portEXIT_CRITICAL(&mux);return true;}
    default:return false;
    }
}

void dash_engine_update(engine_runtime_t *e,float rpm,uint32_t now) {
    bool running=isfinite(rpm) && rpm>=400;
    if(running && !e->running)e->since=now;
    e->running=running;
}
static bool compare(float v,const alarm_condition_t *c) {
    switch(c->op){case CMP_GT:return v>c->value;case CMP_LT:return v<c->value;
    case CMP_GE:return v>=c->value;case CMP_LE:return v<=c->value;
    case CMP_EQ:return fabsf(v-c->value)<=0.0001f;case CMP_NE:return fabsf(v-c->value)>0.0001f;default:return false;}
}
static bool gate(const alarm_prefs_t *a,const ecu_data_t *d,const engine_runtime_t *e,uint32_t now) {
    if(a->grace_ds && (!e->running || now-e->since<(uint32_t)a->grace_ds*100))return false;
    bool result=!a->use_or;
    for(unsigned i=0;i<a->count;i++){
        float v=gauge_channel_read(a->condition[i].channel,d);
        if(!isfinite(v))return false; /* missing inputs never satisfy a condition */
        bool match=compare(v,&a->condition[i]);
        result=a->use_or?(result||match):(result&&match);
    }
    return !a->count || result;
}
static bool state_update(alarm_state_t *s,bool enabled,bool crossed,bool keep,uint32_t now,uint32_t delay) {
    if(!enabled){*s=(alarm_state_t){0};return false;}
    if(s->active){if(keep)return true;*s=(alarm_state_t){0};}
    if(!crossed){s->pending=false;return false;}
    if(!s->pending){s->pending=true;s->since=now;}
    if(now-s->since>=delay)s->active=true;
    return s->active;
}
/* Compare the logical fields, never padding or bytes after a NUL. */
static bool same_config(const gauge_config_t *a,const gauge_config_t *b) {
    return a->channel==b->channel && a->normal_color==b->normal_color &&
        a->warn_low_color==b->warn_low_color && a->danger_low_color==b->danger_low_color &&
        a->warn_high_color==b->warn_high_color && a->danger_high_color==b->danger_high_color &&
        a->min_value==b->min_value && a->max_value==b->max_value &&
        a->warn_low==b->warn_low && a->danger_low==b->danger_low &&
        a->warn_high==b->warn_high && a->danger_high==b->danger_high &&
        a->low_enabled==b->low_enabled && a->high_enabled==b->high_enabled &&
        a->alternate_unit==b->alternate_unit;
}
static bool same_alarm(const alarm_prefs_t *a,const alarm_prefs_t *b) {
    if(a->count!=b->count || a->use_or!=b->use_or || a->delay_ds!=b->delay_ds ||
       a->grace_ds!=b->grace_ds || a->hysteresis!=b->hysteresis) return false;
    for(unsigned i=0;i<2;i++) if(a->condition[i].channel!=b->condition[i].channel ||
        a->condition[i].op!=b->condition[i].op || a->condition[i].value!=b->condition[i].value) return false;
    return true;
}
static bool same_prefs(const slot_prefs_t *a,const slot_prefs_t *b) {
    return a->gauge.smoothing==b->gauge.smoothing && a->gauge.precision==b->gauge.precision &&
        a->gauge.placement==b->gauge.placement &&
        strncmp(a->gauge.name,b->gauge.name,DASH_NAME_LEN)==0 &&
        strncmp(a->title,b->title,sizeof(a->title))==0 &&
        same_alarm(&a->alarm[0],&b->alarm[0]) && same_alarm(&a->alarm[1],&b->alarm[1]);
}
float dash_filter_and_alarm(gauge_runtime_t *r,const gauge_config_t *c,const slot_prefs_t *p,const ecu_data_t *d,const engine_runtime_t *e,float raw,uint32_t now,uint8_t *color) {
    if(!r->initialized || !same_config(&r->config,c) || !same_prefs(&r->prefs,p)) {
        memset(r,0,sizeof(*r));r->initialized=true;r->config=*c;r->prefs=*p;r->filtered=NAN;
    }
    if(!isfinite(raw)){r->filtered=NAN;memset(r->alarm,0,sizeof(r->alarm));*color=7;return NAN;}
    float alpha=1.0f-(float)p->gauge.smoothing/100.0f;
    r->filtered=p->gauge.smoothing && isfinite(r->filtered)?r->filtered+alpha*(raw-r->filtered):raw;
    bool active[2][2];
    const float threshold[2][2]={{c->warn_low,c->danger_low},{c->warn_high,c->danger_high}};
    for(unsigned i=0;i<2;i++){
        const alarm_prefs_t *a=&p->alarm[i];
        bool enabled=(i?c->high_enabled:c->low_enabled) && gate(a,d,e,now);
        for(unsigned j=0;j<2;j++){
            float t=threshold[i][j];
            active[i][j]=state_update(&r->alarm[i][j],enabled,i?raw>=t:raw<=t,
                i?raw>=t-a->hysteresis:raw<=t+a->hysteresis,now,(uint32_t)a->delay_ds*100);
        }
    }
    *color=active[0][1]?c->danger_low_color:active[1][1]?c->danger_high_color:
      active[0][0]?c->warn_low_color:active[1][0]?c->warn_high_color:c->normal_color;
    return r->filtered;
}
unsigned dash_precision(const gauge_config_t *c,const gauge_prefs_t *p){
    return p->precision==255?(gauge_step(c)<1?1:0):p->precision;
}
const char *dash_display_unit(const gauge_config_t *c){
    const char *u=gauge_unit(c);
    if(!strcmp(u,"F"))return "°F";
    if(!strcmp(u,"C"))return "°C";
    if(!strcmp(u,"deg"))return "°";
    return u;
}
void dash_format_reading(char *out,size_t n,const gauge_config_t *c,const gauge_prefs_t *p,float value,bool beside){
    if(!isfinite(value)){snprintf(out,n,"--");return;}
    const char *u=beside?dash_display_unit(c):"";
    const char *sep=*u && strcmp(u,"%") && strncmp(u,"°",2)?" ":"";
    snprintf(out,n,"%.*f%s%s",(int)dash_precision(c,p),(double)value,sep,u);
}

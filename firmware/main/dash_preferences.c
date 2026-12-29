#include "dash_preferences.h"
#include <string.h>
#include <math.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "nvs.h"

typedef struct { uint32_t rgb; char name[DASH_NAME_LEN]; } palette_entry_t;
typedef struct {
    gauge_prefs_t gauge[GAUGE_SLOTS];
    alarm_prefs_t alarm[GAUGE_SLOTS][2];
    char alias[GAUGE_CHANNEL_COUNT][DASH_NAME_LEN];
    palette_entry_t palette[DASH_PALETTE_MAX];
    uint8_t count;
    brightness_prefs_t brightness;
} preferences_t;
static preferences_t settings, save_copy;
static portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
static bool dirty;
static const palette_entry_t initial_palette[]={
    {0x25C9E8,"Cyan"},{0xFF9B42,"Orange"},{0x43D18B,"Green"},{0xF05252,"Red"},
    {0xF2F6FA,"White"},{0x4285F4,"Blue"},{0xF5D45D,"Yellow"},{0x8795A4,"Gray"}};
static void defaults(preferences_t *s) {
    memset(s,0,sizeof(*s));
    for(unsigned i=0;i<GAUGE_SLOTS;i++) s->gauge[i].precision=255;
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
    for(unsigned i=0;i<GAUGE_SLOTS;i++) if(!gauge_valid(&s->gauge[i]) ||
      !alarm_valid(&s->alarm[i][0]) || !alarm_valid(&s->alarm[i][1])) return false;
    for(unsigned i=0;i<GAUGE_CHANNEL_COUNT;i++) if(!name_valid(s->alias[i])) return false;
    for(unsigned i=0;i<s->count;i++) if(s->palette[i].rgb>0xffffff || !name_valid(s->palette[i].name) || !s->palette[i].name[0]) return false;
    return true;
}
void dash_prefs_init(void) {
    defaults(&settings);
    nvs_handle_t h;
    if(nvs_open("dash_prefs",NVS_READONLY,&h)==ESP_OK) {
        size_t n=sizeof(save_copy);
        if(nvs_get_blob(h,"prefs_v1",&save_copy,&n)==ESP_OK && n==sizeof(save_copy) && all_valid(&save_copy))
            settings=save_copy;
        nvs_close(h);
    }
    dirty=false;
}
void dash_prefs_save_pending(void) {
    portENTER_CRITICAL(&mux);
    bool pending=dirty;
    if(pending){save_copy=settings;dirty=false;}
    portEXIT_CRITICAL(&mux);
    if(!pending)return;
    nvs_handle_t h;
    bool ok=false;
    if(nvs_open("dash_prefs",NVS_READWRITE,&h)==ESP_OK) {
        ok=nvs_set_blob(h,"prefs_v1",&save_copy,sizeof(save_copy))==ESP_OK && nvs_commit(h)==ESP_OK;
        nvs_close(h);
    }
    if(!ok){portENTER_CRITICAL(&mux);dirty=true;portEXIT_CRITICAL(&mux);}
}
void dash_prefs_slot(unsigned slot,unsigned ch,slot_prefs_t *out) {
    memset(out,0,sizeof(*out));
    if(slot>=GAUGE_SLOTS || ch>=GAUGE_CHANNEL_COUNT)return;
    portENTER_CRITICAL(&mux);
    out->gauge=settings.gauge[slot];
    memcpy(out->alarm,settings.alarm[slot],sizeof(out->alarm));
    const char *name=out->gauge.name[0]?out->gauge.name:settings.alias[ch][0]?settings.alias[ch]:gauge_channels[ch].name;
    snprintf(out->title,sizeof(out->title),"%s",name);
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
void dash_prefs_unit_changed(unsigned slot,const gauge_config_t *old,const gauge_config_t *next) {
    if(slot>=GAUGE_SLOTS || old->channel!=next->channel || old->alternate_unit==next->alternate_unit)return;
    /* Convert differences without applying a temperature offset. */
    gauge_config_t native=*next;native.alternate_unit=1;
    float scale=gauge_convert(&native,1)-gauge_convert(&native,0);
    if(!next->alternate_unit)scale=1/scale;
    portENTER_CRITICAL(&mux);
    for(unsigned i=0;i<2;i++)settings.alarm[slot][i].hysteresis=fminf(1000000,settings.alarm[slot][i].hysteresis*scale);
    dirty=true;portEXIT_CRITICAL(&mux);
}
void dash_prefs_reset_alarms(unsigned slot) {
    if(slot>=GAUGE_SLOTS)return;
    portENTER_CRITICAL(&mux);memset(settings.alarm[slot],0,sizeof(settings.alarm[slot]));dirty=true;portEXIT_CRITICAL(&mux);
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
    case PREF_GAUGE:{const gauge_prefs_t *g=&settings.gauge[index];p[3]=g->smoothing;p[4]=g->precision;p[5]=g->placement;memcpy(p+6,g->name,DASH_NAME_LEN);break;}
    case PREF_ALARM:{const alarm_prefs_t *a=&settings.alarm[index/2][index%2];p[3]=a->count;p[4]=a->use_or;
        put16(p+5,a->delay_ds);put16(p+7,a->grace_ds);putf(p+9,a->hysteresis);
        for(unsigned i=0;i<2;i++){p[13+6*i]=a->condition[i].channel;p[14+6*i]=a->condition[i].op;putf(p+15+6*i,a->condition[i].value);}break;}
    case PREF_ALIAS:memcpy(p+3,settings.alias[index],DASH_NAME_LEN);break;
    case PREF_PALETTE:if(index<settings.count){const palette_entry_t *e=&settings.palette[index];p[3]=(uint8_t)(e->rgb>>16);p[4]=(uint8_t)(e->rgb>>8);p[5]=(uint8_t)e->rgb;memcpy(p+6,e->name,DASH_NAME_LEN);}break;
    case PREF_BRIGHTNESS:p[3]=settings.brightness.day;p[4]=settings.brightness.night;p[5]=settings.brightness.active;break;
    }
    portEXIT_CRITICAL(&mux);return n;
}
bool dash_prefs_unpack(const uint8_t *p,unsigned n) {
    if(!p || n<3 || p[0]!=1 || packet_len(p[1],p[2])!=n)return false;
    unsigned index=p[2];bool ok=false;
    switch(p[1]){
    case PREF_GAUGE:{gauge_prefs_t g={.smoothing=p[3],.precision=p[4],.placement=p[5]};memcpy(g.name,p+6,DASH_NAME_LEN);
        if(!gauge_valid(&g))return false;
        portENTER_CRITICAL(&mux);settings.gauge[index]=g;dirty=true;portEXIT_CRITICAL(&mux);return true;}
    case PREF_ALARM:{alarm_prefs_t a={.count=p[3],.use_or=p[4],.delay_ds=get16(p+5),.grace_ds=get16(p+7),.hysteresis=getf(p+9)};
        for(unsigned i=0;i<2;i++)a.condition[i]=(alarm_condition_t){p[13+6*i],p[14+6*i],getf(p+15+6*i)};
        if(!alarm_valid(&a))return false;
        portENTER_CRITICAL(&mux);settings.alarm[index/2][index%2]=a;dirty=true;portEXIT_CRITICAL(&mux);return true;}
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
float dash_filter_and_alarm(gauge_runtime_t *r,const gauge_config_t *c,const slot_prefs_t *p,const ecu_data_t *d,const engine_runtime_t *e,float raw,uint32_t now,uint8_t *color) {
    if(!r->initialized || memcmp(&r->config,c,sizeof(*c)) || memcmp(&r->prefs,p,sizeof(*p))) {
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

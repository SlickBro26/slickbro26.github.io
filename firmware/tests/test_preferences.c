#include "dash_preferences.h"
#include "nvs.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
static unsigned writes;
static uint8_t saved[4096], saved_gauges[512];
static size_t saved_len,gauge_len;
esp_err_t nvs_open(const char *ns,int mode,nvs_handle_t *h){
    (void)mode;
    if(!strcmp(ns,"dash_prefs"))*h=1;
    else if(!strcmp(ns,"dash_gauges"))*h=2;
    else return -1;
    return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t h,const char *key,void *out,size_t *n){
    size_t len=h==1?saved_len:gauge_len;
    const uint8_t *src=h==1?saved:saved_gauges;
    if(strcmp(key,h==1?"prefs_v1":"slots_v3")||!len||*n<len)return -1;
    memcpy(out,src,len);*n=len;return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t h,const char *key,const void *in,size_t n){
    if(h==1){assert(!strcmp(key,"prefs_v1")&&n<=sizeof(saved));memcpy(saved,in,n);saved_len=n;}
    else {assert(!strcmp(key,"slots_v3")&&n<=sizeof(saved_gauges));memcpy(saved_gauges,in,n);gauge_len=n;}
    writes++;return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t h){(void)h;return ESP_OK;}
void nvs_close(nvs_handle_t h){(void)h;}
static void f32(uint8_t *b,float v){memcpy(b,&v,4);}
static void name(uint8_t *b,const char *s){memset(b,0,16);strcpy((char*)b,s);}
static float eval(gauge_runtime_t *r,const gauge_config_t *c,slot_prefs_t *p,ecu_data_t *d,engine_runtime_t *e,float raw,uint32_t now,uint8_t expected) {
    uint8_t color=255;float v=dash_filter_and_alarm(r,c,p,d,e,raw,now,&color);
    if(color!=expected)fprintf(stderr,"At %u: color %u expected %u\n",now,color,expected);
    assert(color==expected);return v;
}
int main(void){
    /* Existing NVS settings migrate unchanged, including thresholds, units and indices. */
    gauge_config_init();
    gauge_config_t c;gauge_config_get(1,&c);
    c.normal_color=1;c.warn_high=12;c.high_enabled=true;gauge_config_set(1,&c);gauge_config_save();
    unsigned before=writes;
    gauge_config_init();gauge_config_t restored;gauge_config_get(1,&restored);
    assert(restored.warn_high==12 && restored.high_enabled && restored.normal_color==1);
    dash_prefs_init();assert(dash_palette_count()==8&&dash_palette_rgb(0)==0x25C9E8);
    dash_prefs_save_pending();assert(writes==before);
    slot_prefs_t p;dash_prefs_slot(1,c.channel,&p);assert(p.gauge.precision==255&&!p.gauge.smoothing&&!p.gauge.placement);
    assert(!strcmp(p.title,"Boost"));
    uint8_t b[PREF_PACKET_MAX];unsigned n=dash_prefs_pack(PREF_GAUGE,1,b);
    assert(n==22&&b[4]==255);b[3]=90;b[4]=2;b[5]=UNIT_BESIDE;name(b+6,"Turbo");
    assert(dash_prefs_unpack(b,n));b[3]=99;assert(!dash_prefs_unpack(b,n));b[3]=90;
    n=dash_prefs_pack(PREF_ALIAS,c.channel,b);name(b+3,"Manifold");assert(dash_prefs_unpack(b,n));
    dash_prefs_slot(1,c.channel,&p);assert(!strcmp(p.title,"Turbo"));
    n=dash_prefs_pack(PREF_GAUGE,1,b);name(b+6,"");assert(dash_prefs_unpack(b,n));
    dash_prefs_slot(1,c.channel,&p);assert(!strcmp(p.title,"Manifold"));
    char buf[64];dash_format_reading(buf,sizeof(buf),&c,&p.gauge,5.2f,true);assert(!strcmp(buf,"5.20 PSI"));
    gauge_config_t timing={.channel=14};dash_format_reading(buf,sizeof(buf),&timing,&p.gauge,16,true);assert(!strcmp(buf,"16.00°"));
    dash_format_reading(buf,sizeof(buf),&c,&p.gauge,NAN,true);assert(!strcmp(buf,"--"));
    n=dash_prefs_pack(PREF_PALETTE,8,b);assert(n==22&&!b[6]);name(b+6,"Purple");b[3]=0x12;b[4]=0x34;b[5]=0x56;
    b[2]=9;assert(!dash_prefs_unpack(b,n));b[2]=8;assert(dash_prefs_unpack(b,n));
    assert(dash_palette_count()==9&&dash_palette_rgb(8)==0x123456);
    for(unsigned i=9;i<16;i++){b[2]=(uint8_t)i;assert(dash_prefs_unpack(b,n));}
    b[2]=16;assert(!dash_prefs_unpack(b,n));assert(dash_palette_count()==16);
    n=dash_prefs_pack(PREF_PALETTE,0,b);name(b+6,"Cyan edited");b[3]=1;b[4]=2;b[5]=3;assert(dash_prefs_unpack(b,n));
    assert(dash_palette_rgb(0)==0x010203);
    n=dash_prefs_pack(PREF_BRIGHTNESS,0,b);assert(n==6&&b[3]==100&&b[4]==25&&b[5]==0);
    b[4]=0;assert(!dash_prefs_unpack(b,n));b[4]=10;assert(dash_prefs_unpack(b,n));dash_brightness_toggle();
    brightness_prefs_t brightness;dash_brightness_get(&brightness);assert(brightness.active==1&&brightness.night==10);
    n=dash_prefs_pack(PREF_ALARM,3,b);assert(n==25);b[3]=2;b[4]=0;b[5]=10;b[7]=5;f32(b+9,1);
    b[13]=0;b[14]=CMP_GT;f32(b+15,1000);b[19]=10;b[20]=CMP_GE;f32(b+21,50);assert(dash_prefs_unpack(b,n));
    b[13]=130;assert(!dash_prefs_unpack(b,n));b[13]=0;
    dash_prefs_slot(1,c.channel,&p);assert(p.alarm[1].delay_ds==10&&p.alarm[1].grace_ds==5&&p.alarm[1].count==2&&p.alarm[1].hysteresis==1);
    gauge_config_t alt=c;gauge_set_unit(&alt,1);dash_prefs_unit_changed(1,&c,&alt);dash_prefs_slot(1,c.channel,&p);
    assert(fabsf(p.alarm[1].hysteresis-6.894757f)<.001f);
    dash_prefs_unit_changed(1,&alt,&c);dash_prefs_slot(1,c.channel,&p);
    assert(fabsf(p.alarm[1].hysteresis-1)<.001f);
    c.normal_color=8;gauge_config_set(1,&c);
    dash_prefs_save_pending();gauge_config_save();before=writes;dash_prefs_save_pending();gauge_config_save();assert(writes==before);
    dash_prefs_init();gauge_config_init();gauge_config_get(1,&restored);assert(restored.normal_color==8);
    assert(dash_palette_count()==16&&dash_palette_rgb(8)==0x123456&&dash_palette_rgb(0)==0x010203);
    dash_brightness_get(&brightness);assert(brightness.active==1&&brightness.night==10);
    dash_prefs_slot(1,c.channel,&p);assert(p.gauge.smoothing==90&&p.alarm[1].delay_ds==10&&!strcmp(p.title,"Manifold"));
    /* Raw threshold fires despite EMA, both gates required; grace and delays are independent. */
    c.warn_high=10;c.danger_high=20;c.high_enabled=true;c.low_enabled=false;
    ecu_data_t d={.rpm=1500,.tps=60};engine_runtime_t e={0};gauge_runtime_t r={0};
    dash_engine_update(&e,d.rpm,100);
    assert(eval(&r,&c,&p,&d,&e,0,100,c.normal_color)==0);
    assert(eval(&r,&c,&p,&d,&e,12,200,c.normal_color)<10);
    eval(&r,&c,&p,&d,&e,12,600,c.normal_color); /* grace elapsed, warn pending */
    eval(&r,&c,&p,&d,&e,21,1100,c.normal_color); /* danger starts independently */
    assert(eval(&r,&c,&p,&d,&e,21,1600,c.warn_high_color)<10);
    eval(&r,&c,&p,&d,&e,21,2100,c.danger_high_color);
    eval(&r,&c,&p,&d,&e,19.5f,2200,c.danger_high_color);
    eval(&r,&c,&p,&d,&e,18,2300,c.warn_high_color);
    eval(&r,&c,&p,&d,&e,9.5f,2400,c.warn_high_color);
    eval(&r,&c,&p,&d,&e,8,2500,c.normal_color);
    d.tps=NAN;eval(&r,&c,&p,&d,&e,30,3000,c.normal_color);
    assert(isnan(eval(&r,&c,&p,&d,&e,NAN,3100,7)));
    d.tps=60;assert(eval(&r,&c,&p,&d,&e,20,3200,c.normal_color)==20);
    /* OR semantics, low alarm, no grace/delay. */
    memset(p.alarm,0,sizeof(p.alarm));p.alarm[0].count=2;p.alarm[0].use_or=1;
    p.alarm[0].condition[0]=(alarm_condition_t){0,CMP_GT,5000};
    p.alarm[0].condition[1]=(alarm_condition_t){10,CMP_GE,50};
    c.high_enabled=false;c.low_enabled=true;c.warn_low=5;c.danger_low=1;
    eval(&r,&c,&p,&d,&e,3,3300,c.warn_low_color);eval(&r,&c,&p,&d,&e,0,3400,c.danger_low_color);
    d.tps=NAN;eval(&r,&c,&p,&d,&e,0,3500,c.normal_color);
    /* Timer arithmetic across millisecond wrap. */
    p.alarm[0].count=0;p.alarm[0].delay_ds=2;memset(&r,0,sizeof(r));
    eval(&r,&c,&p,&d,&e,3,UINT32_MAX-99,c.normal_color);
    eval(&r,&c,&p,&d,&e,3,100,c.warn_low_color);
    dash_prefs_reset_alarms(1);dash_prefs_slot(1,c.channel,&p);assert(!p.alarm[1].count&&!p.alarm[1].hysteresis);
    puts("V6.2 preferences, legacy NVS migration, RGB, naming, unit conversion, brightness, smoothing and conditional alarm tests passed.");
}

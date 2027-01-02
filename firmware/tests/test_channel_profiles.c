#include "dash_preferences.h"
#include "dash_layout.h"
#include "nvs.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
typedef struct { unsigned ns;char key[16];size_t n;uint8_t data[4096]; } blob_t;
static blob_t records[200];
static unsigned fail_write,profile_writes,fail_commit;
static blob_t *record(unsigned ns,const char *key,bool alloc){
    for(unsigned i=0;i<200;i++)if(records[i].ns==ns&&!strcmp(records[i].key,key))return &records[i];
    if(alloc)for(unsigned i=0;i<200;i++)if(!records[i].ns){records[i].ns=ns;strcpy(records[i].key,key);return &records[i];}
    return NULL;
}
esp_err_t nvs_open(const char *ns,int mode,nvs_handle_t *h){
    (void)mode;*h=!strcmp(ns,"dash_gauges")?1:!strcmp(ns,"dash_prefs")?2:!strcmp(ns,"dash_ui")?3:!strcmp(ns,"dash_profiles")?4:0;
    return *h?ESP_OK:-1;
}
esp_err_t nvs_get_blob(nvs_handle_t h,const char *key,void *p,size_t *n){
    blob_t *b=record(h,key,false);if(!b||!b->n)return ESP_ERR_NVS_NOT_FOUND;
    if(*n<b->n)return -1;
    *n=b->n;memcpy(p,b->data,*n);return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t h,const char *key,const void *p,size_t n){
    if(fail_write){fail_write--;return -1;}
    blob_t *b=record(h,key,true);assert(b&&n<=sizeof(b->data));b->n=n;memcpy(b->data,p,n);
    if(h==4)profile_writes++;
    return ESP_OK;
}
esp_err_t nvs_erase_key(nvs_handle_t h,const char *key){
    blob_t *b=record(h,key,false);if(!b||!b->n)return ESP_ERR_NVS_NOT_FOUND;
    b->n=0;return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t h){(void)h;if(fail_commit){fail_commit--;return -1;}return ESP_OK;}
void nvs_close(nvs_handle_t h){(void)h;}
static void slot(unsigned n,unsigned ch,float max){
    gauge_config_t c;gauge_config_defaults((uint8_t)ch,&c);c.max_value=max;gauge_config_set(n,&c);
}
static void check(unsigned n,unsigned ch,float max,unsigned smoothing,unsigned placement,const char *name){
    gauge_config_t c;slot_prefs_t p;dash_slot_snapshot(n,&c,&p);
    assert(c.channel==ch&&c.max_value==max&&p.gauge.smoothing==smoothing&&p.gauge.placement==placement&&!strcmp(p.gauge.name,name));
}
static void pref(unsigned slot,unsigned smooth,unsigned precision,unsigned placement,const char *name){
    uint8_t g[22]={1,PREF_GAUGE,(uint8_t)slot,(uint8_t)smooth,(uint8_t)precision,(uint8_t)placement};
    memcpy(g+6,name,strlen(name));assert(dash_prefs_unpack(g,sizeof(g)));
}
static void change_profile_max(uint8_t *p,float max){memcpy(p+14,&max,4);}
int main(void){
    gauge_config_init();dash_prefs_init();dash_layout_init();
    dash_layout_t layout;dash_layout_get(&layout);
    slot(0,1,42);slot(1,1,99);slot(6,7,700);slot(2,7,320);
    pref(0,40,2,3,"Main boost");pref(1,90,1,1,"Other boost");
    uint8_t alarm[25]={1,PREF_ALARM,0,1,0,4,0,5,0};float hysteresis=1.5f;memcpy(alarm+9,&hysteresis,4);
    assert(dash_prefs_unpack(alarm,sizeof(alarm)));
    assert(dash_config_save_pending());
    fail_write=1;assert(!dash_profiles_init(&layout));
    assert(!record(4,"schema",false)||!record(4,"schema",false)->n);
    assert(dash_profiles_init(&layout));assert(record(4,"schema",false)->n==1);
    check(0,1,42,40,3,"Main boost");check(1,1,42,40,1,"Other boost");
    check(6,7,320,0,0,""); // visible slot 2 wins over hidden slot 6
    uint8_t p[80];assert(dash_profile_pack(1,p)==80);
    assert(p[34]==40&&p[35]==2&&p[36]==1);
    uint8_t invalid[80];memcpy(invalid,p,sizeof(p));invalid[34]=97;assert(!dash_profile_unpack(invalid,sizeof(invalid)));
    memcpy(invalid,p,sizeof(p));float nan=NAN;memcpy(invalid+14,&nan,4);assert(!dash_profile_unpack(invalid,sizeof(invalid)));
    // Unchanged profiles never rewrite flash.
    unsigned before=profile_writes;assert(dash_profile_unpack(p,sizeof(p)));assert(dash_profiles_save_pending());assert(before==profile_writes);
    // Change channel through old on-device API: saved boost profile remains unused.
    gauge_config_t cfg;gauge_config_defaults(0,&cfg);dash_config_edit_slot(0,&cfg);dash_config_edit_slot(1,&cfg);
    check(0,0,7000,0,3,"Main boost");check(1,0,7000,0,1,"Other boost");
    change_profile_max(p,55);assert(dash_profile_unpack(p,sizeof(p)));
    fail_commit=1;assert(!dash_profiles_save_pending());assert(dash_profiles_save_pending());
    assert(dash_config_save_pending());
    gauge_config_init();dash_prefs_init();dash_layout_init();assert(dash_profiles_init(&layout));
    gauge_config_defaults(1,&cfg);cfg.max_value=123;dash_config_edit_slot(23,&cfg);
    check(23,1,55,40,0,""); // unused profile survived reinitialization, reassignment ignores incoming stale defaults
    dash_config_get_slot(23,&cfg);cfg.max_value=60;dash_config_edit_slot(23,&cfg);
    dash_config_edit_slot(0,&cfg);check(0,1,60,40,3,"Main boost");
    // Explicit new grouped write changes shared profile atomically without touching position-only prefs in other slots.
    uint8_t g[22]={1,PREF_GAUGE,23,65,3,2},lo[25]={1,PREF_ALARM,46},hi[25]={1,PREF_ALARM,47};
    memcpy(g+6,"Other view",10);cfg.max_value=65;
    assert(dash_gauge_profile_bundle_apply(23,&cfg,g,lo,hi));
    check(23,1,65,65,2,"Other view");check(0,1,65,65,3,"Main boost");
    // Startup selection, invalid packet, 10 s dwell, non-gauge exclusion, and saved restart.
    uint8_t start[6]={1,DASH_STARTUP_KIND,0,0,1,0};assert(dash_startup_unpack(start,6));assert(dash_startup_page()==1);
    start[3]=1;assert(dash_startup_unpack(start,6));assert(dash_startup_page()==0);
    dash_startup_observe(1,100);assert(!dash_startup_tick(10099));assert(dash_startup_tick(10100));assert(dash_startup_page()==1);
    dash_startup_observe(2,10200);assert(!dash_startup_tick(40000));assert(dash_startup_page()==1);
    start[4]=6;assert(!dash_startup_unpack(start,6));
    assert(dash_startup_save_pending());dash_layout_init();assert(dash_startup_page()==1);
    uint8_t page[12];dash_layout_pack(page);page[1]=1;assert(dash_layout_unpack(page,12));assert(dash_startup_page()==0);
    puts("RC4 shared channel migration, unseen profile, independent positions, grouped edits, persistence retry, startup dwell and fallback passed.");
}

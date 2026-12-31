#include "ecu_data.h"
#include "gauge_config.h"
#include "dash_preferences.h"
#include "page_fonts.h"
#include "dash_layout.h"
#include "ota_credentials.h"
#include "settings_sync.h"
#include "ota_policy.h"
#include "ble_session.h"
#include "nvs.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

typedef struct { const char *name; unsigned ns; unsigned char bytes[4096];size_t n; } blob_t;
static blob_t blobs[]={{.name="slots_v3",.ns=1},{.name="can_custom_v1",.ns=1},{.name="can_tx_v1",.ns=1},{.name="inj_events_v1",.ns=1},
 {.name="prefs_v1",.ns=2},{.name="cfg_tx_v1",.ns=2},{.name="fonts_v1",.ns=3},{.name="password_v1",.ns=4},{.name="layout_v1",.ns=3},{.name="fill_v1",.ns=3},
 {.name="g06_v1",.ns=2},{.name="g23_v1",.ns=2}};
static unsigned fail_open,fail_set,fail_commit,sets,commits,opens;
static bool change_during_save;
static blob_t *find_blob(unsigned ns,const char *key){
    for(unsigned i=0;i<sizeof(blobs)/sizeof(*blobs);i++)if(blobs[i].ns==ns&&!strcmp(blobs[i].name,key))return &blobs[i];
    return NULL;
}
esp_err_t nvs_open(const char *ns,int mode,nvs_handle_t *h){
    (void)mode;opens++;
    if(fail_open){fail_open--;return -1;}
    if(!strcmp(ns,"dash_gauges"))*h=1;else if(!strcmp(ns,"dash_prefs"))*h=2;
    else if(!strcmp(ns,"dash_ui"))*h=3;else if(!strcmp(ns,"dash_ota"))*h=4;else return -1;
    return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t h,const char *key,void *out,size_t *n){
    blob_t *b=find_blob(h,key);if(!b||!b->n)return ESP_ERR_NVS_NOT_FOUND;
    if(*n<b->n)return -1;
    memcpy(out,b->bytes,b->n);*n=b->n;return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t h,const char *key,const void *in,size_t n){
    sets++;
    if(fail_set && --fail_set==0)return -1;
    blob_t *b=find_blob(h,key);assert(b && n<=sizeof(b->bytes));
    memcpy(b->bytes,in,n);b->n=n;
    if(change_during_save && !strcmp(key,"can_custom_v1")){
        change_during_save=false;assert(ecu_injection_events_set(7));settings_changed();
    }
    return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t h){(void)h;commits++;if(fail_commit){fail_commit--;return -1;}return ESP_OK;}
void nvs_close(nvs_handle_t h){(void)h;}
esp_err_t nvs_erase_key(nvs_handle_t h,const char *key){
    blob_t *b=find_blob(h,key);if(!b || !b->n)return ESP_ERR_NVS_NOT_FOUND;b->n=0;return ESP_OK;
}
void esp_fill_random(void *p,size_t n){memset(p,0xab,n);}
static float persisted_events(void){float v;memcpy(&v,find_blob(1,"inj_events_v1")->bytes,sizeof(v));return v;}
static unsigned called;static bool save_ok,blank_ok,wifi_ok;
static bool save_cb(void){called=called*10+1;return save_ok;}
static bool blank_cb(void){called=called*10+2;return blank_ok;}
static bool wifi_cb(void){called=called*10+3;return wifi_ok;}
int main(void){
    gauge_config_init();dash_prefs_init();page_fonts_init();dash_layout_init();ecu_custom_load();
    ota_credentials_init();
    char password[OTA_PASSWORD_MAX+1];assert(ota_password_get(password));
    assert(strcmp(password,"abababababababababababab")==0&&strlen(password)==24);
    assert(!ota_password_valid((const uint8_t*)"short",5));
    assert(!ota_password_valid((const uint8_t*)"contains space",14));
    assert(!ota_password_valid(NULL,20));
    assert(ota_credentials_save_pending());
    assert(ota_password_set((const uint8_t*)"Unique-OTA-2026",15));
    fail_commit=1;assert(!ota_credentials_save_pending());assert(ota_credentials_save_pending());
    ota_credentials_init();assert(ota_password_get(password)&&!strcmp(password,"Unique-OTA-2026"));

    custom_sensor_cfg_t cfg={.id=1512,.width=2,.offset=0,.flags=1,.multiplier=1};
    assert(ecu_custom_set(0,&cfg));assert(ecu_injection_events_set(2));settings_changed();
    assert(settings_status()==SETTINGS_PENDING);
    fail_open=1;assert(!settings_save_pending()&&settings_status()==SETTINGS_RETRY);
    fail_set=2;assert(!settings_save_pending()&&settings_status()==SETTINGS_RETRY);
    fail_commit=1;assert(!settings_save_pending()&&settings_status()==SETTINGS_RETRY);
    assert(settings_save_pending()&&settings_status()==SETTINGS_SAVED&&persisted_events()==2);
    unsigned writes=sets;assert(settings_save_pending()&&sets==writes);
    assert(ecu_injection_events_set(3));settings_changed();change_during_save=true;
    assert(!settings_save_pending()&&settings_status()==SETTINGS_PENDING&&persisted_events()==3);
    assert(settings_save_pending()&&persisted_events()==7&&settings_status()==SETTINGS_SAVED);
    ecu_custom_load();assert(ecu_injection_events_get()==7);writes=sets;assert(ecu_custom_save_pending()&&sets==writes);
    assert(ecu_injection_events_set(8));cfg.id=1513;assert(ecu_custom_set(0,&cfg));
    fail_set=3;assert(!ecu_custom_save_pending());assert(find_blob(1,"can_tx_v1")->n);
    ecu_custom_load();assert(ecu_injection_events_get()==8);custom_sensor_cfg_t read;assert(ecu_custom_get(0,&read)&&read.id==1513);
    assert(ecu_custom_save_pending()&&persisted_events()==8&&find_blob(1,"can_tx_v1")->n==0);

    gauge_config_t g;gauge_config_get(1,&g);gauge_config_t original=g;
    uint8_t gp[22],a[25],b[25];dash_prefs_pack(PREF_GAUGE,1,gp);dash_prefs_pack(PREF_ALARM,2,a);dash_prefs_pack(PREF_ALARM,3,b);
    gp[3]=90;g.warn_high=15;b[3]=3; /* Invalid final alarm must not change earlier records. */
    assert(!dash_gauge_bundle_apply(1,&g,gp,a,b));
    slot_prefs_t pref;gauge_config_t actual;dash_slot_snapshot(1,&actual,&pref);
    assert(actual.warn_high==original.warn_high&&pref.gauge.smoothing==0);
    b[3]=0;b[2]=1;assert(!dash_gauge_bundle_apply(1,&g,gp,a,b));
    b[2]=3;assert(dash_gauge_bundle_apply(1,&g,gp,a,b));dash_slot_snapshot(1,&actual,&pref);
    assert(actual.warn_high==15&&pref.gauge.smoothing==90);
    settings_changed();assert(page_fonts_set(2,3));assert(ota_password_set((const uint8_t*)"another-pass-456",16));
    fail_open=1;assert(!settings_save_pending()); /* a failed first record must not block the others */
    assert(find_blob(3,"fonts_v1")->n && find_blob(4,"password_v1")->n);
    assert(settings_save_pending());gauge_config_init();dash_prefs_init();dash_slot_snapshot(1,&actual,&pref);
    assert(actual.warn_high==15&&pref.gauge.smoothing==90);
    assert(find_blob(2,"cfg_tx_v1")->n==0);
    /* Simulate losing power between the committed journal and preference mirror. */
    g.warn_high=18;gp[3]=85;assert(dash_gauge_bundle_apply(1,&g,gp,a,b));
    fail_set=3;assert(!dash_config_save_pending());assert(find_blob(2,"cfg_tx_v1")->n>0);
    gauge_config_init();dash_prefs_init();dash_slot_snapshot(1,&actual,&pref);
    assert(actual.warn_high==18&&pref.gauge.smoothing==85);assert(dash_config_save_pending());
    assert(find_blob(2,"cfg_tx_v1")->n==0);
    gauge_config_init();dash_prefs_init();dash_slot_snapshot(1,&actual,&pref);
    assert(actual.warn_high==18&&pref.gauge.smoothing==85);

    /* Legacy records stay the same length. Additional slot records retain
       independent settings, even while their pages or positions are hidden. */
    size_t legacy_len=find_blob(1,"slots_v3")->n;
    size_t prefs_len=find_blob(2,"prefs_v1")->n;
    assert(legacy_len==216 && legacy_len==6*sizeof(gauge_config_t));
    assert(prefs_len==2856); /* V6.3 ABI: unchanged legacy preference record. */
    dash_layout_t layout;dash_layout_get(&layout);
    assert(layout.count==2 && layout.gauges[0]==2 && layout.gauges[1]==4);
    uint8_t lp[DASH_LAYOUT_PACKET_LEN];dash_layout_pack(lp);
    assert(lp[0]==1&&lp[1]==2);
    lp[1]=6;for(unsigned i=2;i<8;i++)lp[i]=4;
    assert(dash_layout_unpack(lp,sizeof(lp)));
    dash_layout_get(&layout);
    bool seen[GAUGE_SLOTS]={0};
    for(unsigned i=0;i<6;i++)for(unsigned j=0;j<4;j++){
        int slot=dash_layout_slot(i,j);assert(slot>=0&&slot<GAUGE_SLOTS&&!seen[slot]);seen[slot]=true;
        assert(dash_layout_visible(&layout,(unsigned)slot));
    }
    assert(dash_layout_slot(0,0)==0&&dash_layout_slot(0,1)==1&&dash_layout_slot(1,0)==2);
    assert(dash_layout_next(&layout,0,-1)==7&&dash_layout_next(&layout,7,1)==0);
    assert(dash_layout_view(&layout,6)==DASH_VIEW_IO&&dash_layout_view(&layout,7)==DASH_VIEW_CONFIG);
    assert(dash_layout_slot(6,0)==-1&&dash_layout_slot(0,4)==-1);
    lp[7]=0;assert(!dash_layout_unpack(lp,sizeof(lp)));lp[7]=4;
    lp[11]=5;assert(!dash_layout_unpack(lp,sizeof(lp)));lp[11]=3;
    assert(!dash_layout_unpack(lp,sizeof(lp)-1));assert(dash_layout_unpack(lp,sizeof(lp)));
    for(unsigned i=0;i<2;i++){
        unsigned id=i?23:6;
        gauge_config_t x;gauge_config_get(id,&x);x.warn_high=x.max_value;
        uint8_t p[22],lo[25],hi[25];dash_prefs_pack(PREF_GAUGE,id,p);dash_prefs_pack(PREF_ALARM,id*2,lo);dash_prefs_pack(PREF_ALARM,id*2+1,hi);
        p[3]=(uint8_t)(i?70:40);memcpy(p+6,i?"Last":"Extra",i?5:6);hi[3]=1;hi[13]=0;hi[14]=CMP_GT;
        assert(dash_gauge_bundle_apply(id,&x,p,lo,hi));
    }
    settings_changed();fail_set=1;assert(!settings_save_pending());assert(settings_status()==SETTINGS_RETRY);
    assert(settings_save_pending()&&settings_status()==SETTINGS_SAVED);
    assert(find_blob(1,"slots_v3")->n==legacy_len&&find_blob(2,"prefs_v1")->n==prefs_len);
    lp[1]=1;lp[2]=1;assert(dash_layout_unpack(lp,sizeof(lp)));
    dash_layout_t smaller;dash_layout_get(&smaller);
    assert(!dash_layout_visible(&smaller,6)&&!dash_layout_visible(&smaller,23));
    assert(dash_layout_view(&smaller,0)==DASH_VIEW_ONE);
    assert(dash_layout_remap(&layout,&smaller,6)==1&&dash_layout_remap(&layout,&smaller,7)==2);
    assert(dash_layout_remap(&layout,&smaller,4)==0);
    settings_changed();assert(settings_save_pending());
    gauge_config_init();dash_prefs_init();dash_layout_init();
    dash_layout_get(&smaller);assert(smaller.count==1&&smaller.extra_fonts[3]==3);
    lp[1]=6;lp[2]=3;assert(dash_layout_unpack(lp,sizeof(lp)));
    dash_layout_get(&layout);assert(dash_layout_view(&layout,0)==DASH_VIEW_THREE);
    assert(dash_layout_visible(&layout,6)&&dash_layout_visible(&layout,23));
    gauge_config_t extra;slot_prefs_t extra_pref;dash_slot_snapshot(6,&extra,&extra_pref);
    assert(!strcmp(extra_pref.title,"Extra")&&extra_pref.gauge.smoothing==40&&extra_pref.alarm[1].count==1);
    dash_slot_snapshot(23,&extra,&extra_pref);assert(!strcmp(extra_pref.title,"Last")&&extra_pref.gauge.smoothing==70);
    dash_slot_snapshot(1,&actual,&pref);assert(actual.warn_high==18&&pref.gauge.smoothing==85);
    assert(!dash_prefs_pack(PREF_GAUGE,24,gp)&&!dash_prefs_pack(PREF_ALARM,48,a));

    /* Layout NVS failure must not acknowledge the save, then retry newest state. */
    lp[1]=5;assert(dash_layout_unpack(lp,sizeof(lp)));settings_changed();
    fail_commit=1;assert(!settings_save_pending()&&settings_status()==SETTINGS_RETRY);
    lp[1]=4;assert(dash_layout_unpack(lp,sizeof(lp)));settings_changed();
    assert(settings_save_pending()&&settings_status()==SETTINGS_SAVED);
    dash_layout_init();dash_layout_get(&layout);assert(layout.count==4);
    unsigned layout_writes=sets;assert(settings_save_pending()&&sets==layout_writes);
    /* Corrupt layout record must recover to original arrangement, not erase anything. */
    blob_t *stored_layout=find_blob(3,"layout_v1");stored_layout->bytes[6]=0;
    dash_layout_init();dash_layout_get(&layout);assert(layout.count==2&&layout.gauges[0]==2&&layout.gauges[1]==4);
    dash_slot_snapshot(23,&extra,&extra_pref);assert(!strcmp(extra_pref.title,"Last"));
    /* Each stable gauge position has its own persisted direction, hidden or visible. */
    for(unsigned i=0;i<GAUGE_SLOTS;i++){
        assert(dash_fill_get(i)==DASH_FILL_LEFT);
        uint8_t p[]={1,(uint8_t)i,(uint8_t)(i%2)};
        assert(dash_fill_unpack(i,p,sizeof(p)));
        uint8_t result[3];dash_fill_pack(i,result);assert(!memcmp(result,p,sizeof(p)));
    }
    uint8_t f[]={1,23,1};
    assert(!dash_fill_unpack(22,f,sizeof(f))&&!dash_fill_unpack(24,f,sizeof(f)));
    assert(!dash_fill_unpack(23,f,2));
    f[0]=2;assert(!dash_fill_unpack(23,f,sizeof(f)));f[0]=1;
    f[2]=2;assert(!dash_fill_unpack(23,f,sizeof(f)));f[2]=1;
    settings_changed();fail_commit=1;
    assert(!settings_save_pending()&&settings_status()==SETTINGS_RETRY);
    f[2]=0;assert(dash_fill_unpack(23,f,sizeof(f)));settings_changed();
    assert(settings_save_pending()&&settings_status()==SETTINGS_SAVED);
    assert(find_blob(3,"fill_v1")->n==25);
    dash_layout_init();
    for(unsigned i=0;i<23;i++)assert(dash_fill_get(i)==i%2);
    assert(dash_fill_get(23)==0);
    assert(find_blob(1,"slots_v3")->n==legacy_len&&find_blob(2,"prefs_v1")->n==prefs_len);
    for(unsigned pos=0;pos<3;pos++)for(unsigned dir=0;dir<2;dir++){
        assert(dash_fill_arc_reverse(DASH_VIEW_ONE,pos,dir)==(dir==1));
        assert(dash_fill_arc_reverse(DASH_VIEW_TWO,pos,dir)==((pos==1)!=(dir==1)));
        assert(dash_fill_arc_reverse(DASH_VIEW_THREE,pos,dir)==((pos>0)!=(dir==1)));
    }
    find_blob(3,"fill_v1")->bytes[24]=2;dash_layout_init();
    for(unsigned i=0;i<GAUGE_SLOTS;i++)assert(dash_fill_get(i)==DASH_FILL_LEFT);
    /* Exhaustively verify all 4^6 arrangements at every active page count. */
    for(unsigned count=1;count<=DASH_MAX_GAUGE_PAGES;count++){
        dash_layout_defaults(&layout);layout.count=(uint8_t)count;
        for(unsigned mask=0;mask<4096;mask++){
            unsigned expected=0;
            for(unsigned i=0;i<6;i++){
                layout.gauges[i]=(uint8_t)(1+((mask>>(2*i))&3));
                if(i<count)expected+=layout.gauges[i];
            }
            unsigned visible=0;for(unsigned id=0;id<GAUGE_SLOTS;id++)visible+=dash_layout_visible(&layout,id);
            assert(visible==expected);
            assert(dash_layout_next(&layout,count+1,1)==0&&dash_layout_next(&layout,0,-1)==count+1);
            assert(dash_layout_view(&layout,count)==DASH_VIEW_IO&&dash_layout_view(&layout,count+1)==DASH_VIEW_CONFIG);
        }
    }

    /* Same logical strings/struct fields, different padding and unused string bytes:
       smoothing and alarm timing must not reset. */
    gauge_runtime_t runtime={0};engine_runtime_t engine={0};ecu_data_t d={0};uint8_t color;
    actual.high_enabled=true;actual.warn_high=10;actual.danger_high=100;
    pref.alarm[1].delay_ds=10;
    float v=dash_filter_and_alarm(&runtime,&actual,&pref,&d,&engine,0,0,&color);assert(v==0);
    v=dash_filter_and_alarm(&runtime,&actual,&pref,&d,&engine,20,100,&color);assert(v<10&&color==actual.normal_color);
    ((unsigned char*)&actual)[offsetof(gauge_config_t,min_value)-1]^=0x55;
    pref.gauge.name[1]='Z'; /* name is empty; bytes after NUL are immaterial */
    v=dash_filter_and_alarm(&runtime,&actual,&pref,&d,&engine,20,1100,&color);
    assert(v<10 && color==actual.warn_high_color);

    ble_session_t session={0};assert(!ble_session_allowed(&session,42,true,true,false));
    assert(ble_session_connect(&session,42));session.slot=5;session.custom=9;session.kind=3;session.index=7;
    assert(!ble_session_connect(&session,43));assert(!ble_session_allowed(&session,43,true,true,false));
    assert(!ble_session_allowed(&session,42,false,true,false));assert(!ble_session_allowed(&session,42,true,false,false));
    assert(!ble_session_allowed(&session,42,true,true,true));assert(ble_session_allowed(&session,42,true,true,false));
    ble_session_reset(&session);assert(!ble_session_allowed(&session,42,true,true,false));
    assert(ble_session_connect(&session,43)&&session.slot==0&&session.custom==0&&session.kind==0&&session.index==0);
    /* RC3: trusted reconnect is authorized only by current link encryption
       and authentication, not by page number or remembered address. */
    assert(!ble_session_allowed(&session,43,false,false,false));
    assert(ble_session_allowed(&session,43,true,true,false));
    assert(!ble_session_pairing_allowed(&session,43,false,false));
    assert(!ble_session_pairing_allowed(&session,43,true,true));
    assert(!ble_session_pairing_allowed(&session,42,true,false));
    assert(ble_session_pairing_allowed(&session,43,true,false));
    /* Stale-bond replacement cannot bypass the fresh-passkey policy. */
    assert(!ble_session_replace_bond_allowed(&session,43,false,false,true,true,true,16));
    assert(!ble_session_replace_bond_allowed(&session,43,true,true,true,true,true,16));
    assert(!ble_session_replace_bond_allowed(&session,42,true,false,true,true,true,16));
    assert(!ble_session_replace_bond_allowed(&session,43,true,false,false,true,true,16));
    assert(!ble_session_replace_bond_allowed(&session,43,true,false,true,false,true,16));
    assert(!ble_session_replace_bond_allowed(&session,43,true,false,true,true,false,16));
    assert(!ble_session_replace_bond_allowed(&session,43,true,false,true,true,true,7));
    assert(ble_session_replace_bond_allowed(&session,43,true,false,true,true,true,16));
    ble_session_reset(&session);
    assert(!ble_session_pairing_allowed(&session,43,true,false));
    assert(!ble_session_replace_bond_allowed(&session,43,true,false,true,true,true,16));


    assert(!ota_upload_expired(0,14000,14999));assert(ota_upload_expired(0,0,15000));
    assert(ota_upload_expired(0,179999,180000));assert(ota_upload_expired(UINT32_MAX-10,UINT32_MAX-10,14990));
    assert(!ota_idle_expired(0,599999)&&ota_idle_expired(0,600000));
    assert(!ota_reboot_due(UINT32_MAX-100,1498)&&ota_reboot_due(UINT32_MAX-100,1499));
    called=0;assert(ota_handoff(save_cb,blank_cb,wifi_cb)==OTA_HANDOFF_SAVE_FAILED&&called==1);
    save_ok=true;called=0;assert(ota_handoff(save_cb,blank_cb,wifi_cb)==OTA_HANDOFF_DISPLAY_FAILED&&called==12);
    blank_ok=true;called=0;assert(ota_handoff(save_cb,blank_cb,wifi_cb)==OTA_HANDOFF_WIFI_FAILED&&called==123);
    wifi_ok=true;called=0;assert(ota_handoff(save_cb,blank_cb,wifi_cb)==OTA_HANDOFF_OK&&called==123);
    puts("RC2: NVS retry, latest edit, password validation/persistence, grouped edit, padding, session isolation, bond policy, OTA deadline/handoff and V6.4 page/slot migration tests passed");
    return 0;
}

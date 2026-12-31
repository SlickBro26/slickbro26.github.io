#include "ecu_data.h"
#include "gauge_config.h"
#include "dash_preferences.h"
#include "page_fonts.h"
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
 {.name="prefs_v1",.ns=2},{.name="cfg_tx_v1",.ns=2},{.name="fonts_v1",.ns=3},{.name="password_v1",.ns=4}};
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
    gauge_config_init();dash_prefs_init();page_fonts_init();ecu_custom_load();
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
    puts("RC2: NVS retry, latest edit, password validation/persistence, grouped edit, padding, session isolation, bond policy and OTA deadline/handoff tests passed");
    return 0;
}

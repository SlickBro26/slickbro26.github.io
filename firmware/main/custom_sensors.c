/* Custom mapping settings. Keep legacy keys readable by older versions and
 * replay a temporary journal if power was interrupted between mirror writes. */
#include "ecu_data.h"
#include "nvs.h"
#include <math.h>

typedef struct {
    custom_sensor_cfg_t slots[CUSTOM_SENSOR_COUNT];
    float events;
} custom_txn_t;

static bool valid_txn(const custom_txn_t *t) {
    if(!isfinite(t->events) || t->events<0 || t->events>24 || floorf(t->events)!=t->events)return false;
    for(unsigned i=0;i<CUSTOM_SENSOR_COUNT;i++){
        const custom_sensor_cfg_t *c=&t->slots[i];
        if(c->id>2047 || c->flags>7 || (c->width!=1 && c->width!=2 && c->width!=4) ||
           (unsigned)c->offset+c->width>8 || !isfinite(c->multiplier) || !isfinite(c->add) ||
           fabsf(c->multiplier)>1000000.0f || fabsf(c->add)>1000000.0f ||
           ((c->flags&1)&&c->multiplier==0))return false;
    }
    return true;
}
void ecu_custom_load(void) {
    nvs_handle_t h;
    if(nvs_open("dash_gauges",NVS_READONLY,&h)!=ESP_OK) return;
    custom_txn_t tx;
    size_t n=sizeof(tx);
    bool replay=nvs_get_blob(h,"can_tx_v1",&tx,&n)==ESP_OK && n==sizeof(tx) && valid_txn(&tx);
    if(replay){
        for(unsigned i=0;i<CUSTOM_SENSOR_COUNT;i++)ecu_custom_set(i,&tx.slots[i]);
        ecu_injection_events_set(tx.events);
    }else{
        n=sizeof(tx.slots);
        if(nvs_get_blob(h,"can_custom_v1",tx.slots,&n)==ESP_OK && n==sizeof(tx.slots))
            for(unsigned i=0;i<CUSTOM_SENSOR_COUNT;i++)ecu_custom_set(i,&tx.slots[i]);
        n=sizeof(tx.events);
        if(nvs_get_blob(h,"inj_events_v1",&tx.events,&n)==ESP_OK && n==sizeof(tx.events))ecu_injection_events_set(tx.events);
    }
    nvs_close(h);
    if(!replay)ecu_custom_take_pending(tx.slots,&tx.events); /* legacy load is not an edit */
}
bool ecu_custom_save_pending(void) {
    custom_txn_t tx={0};
    if(!ecu_custom_take_pending(tx.slots,&tx.events))return true;
    nvs_handle_t h;
    bool ok=false;
    if(nvs_open("dash_gauges",NVS_READWRITE,&h)==ESP_OK) {
        ok=nvs_set_blob(h,"can_tx_v1",&tx,sizeof(tx))==ESP_OK && nvs_commit(h)==ESP_OK &&
           nvs_set_blob(h,"can_custom_v1",tx.slots,sizeof(tx.slots))==ESP_OK &&
           nvs_set_blob(h,"inj_events_v1",&tx.events,sizeof(tx.events))==ESP_OK &&
           nvs_commit(h)==ESP_OK;
        if(ok){
            esp_err_t err=nvs_erase_key(h,"can_tx_v1");
            ok=(err==ESP_OK || err==ESP_ERR_NVS_NOT_FOUND) && nvs_commit(h)==ESP_OK;
        }
        nvs_close(h);
    }
    if(!ok)ecu_custom_retry();
    return ok;
}

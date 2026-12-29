/* Mapping settings, stored independently of the existing six gauge slots. */
#include "ecu_data.h"
#include "nvs.h"
void ecu_custom_load(void) {
    nvs_handle_t h;
    if(nvs_open("dash_gauges",NVS_READONLY,&h)!=ESP_OK) return;
    custom_sensor_cfg_t slots[CUSTOM_SENSOR_COUNT];
    size_t n=sizeof(slots);
    if(nvs_get_blob(h,"can_custom_v1",slots,&n)==ESP_OK && n==sizeof(slots))
        for(unsigned i=0;i<CUSTOM_SENSOR_COUNT;i++) ecu_custom_set(i,&slots[i]);
    float events=0; n=sizeof(events);
    if(nvs_get_blob(h,"inj_events_v1",&events,&n)==ESP_OK && n==sizeof(events)) ecu_injection_events_set(events);
    nvs_close(h);
}
void ecu_custom_save(void) {
    nvs_handle_t h;
    if(nvs_open("dash_gauges",NVS_READWRITE,&h)!=ESP_OK) return;
    custom_sensor_cfg_t slots[CUSTOM_SENSOR_COUNT]={0};
    for(unsigned i=0;i<CUSTOM_SENSOR_COUNT;i++) ecu_custom_get(i,&slots[i]);
    float events=ecu_injection_events_get();
    if(nvs_set_blob(h,"can_custom_v1",slots,sizeof(slots))==ESP_OK &&
       nvs_set_blob(h,"inj_events_v1",&events,sizeof(events))==ESP_OK) nvs_commit(h);
    nvs_close(h);
}

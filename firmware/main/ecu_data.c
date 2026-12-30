#include "ecu_data.h"
#include <math.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static ecu_data_t data;
static uint32_t last[4], rt_last[MS_REALTIME_GROUPS], custom_last[CUSTOM_SENSOR_COUNT];
static bool seen[4], custom_seen[CUSTOM_SENSOR_COUNT];
static custom_sensor_cfg_t mappings[CUSTOM_SENSOR_COUNT];
static uint64_t rt_seen;
static bool custom_dirty;
static float injection_events; /* default disabled, no guessed injector settings */
/* Only the groups containing MS2 fields in the published CAN format. */
static const uint64_t supported =
    UINT64_C(0xffff) | (UINT64_C(1)<<17) | (UINT64_C(1)<<18) |
    (UINT64_C(1)<<26) | (UINT64_C(1)<<27) | (UINT64_C(1)<<28) | (UINT64_C(1)<<29) |
    (UINT64_C(1)<<43) | (UINT64_C(1)<<46) | (UINT64_C(1)<<47) |
    (UINT64_C(1)<<51) | (UINT64_C(1)<<52) | (UINT64_C(1)<<55) |
    (UINT64_C(1)<<57) | (UINT64_C(1)<<58) | (UINT64_C(1)<<59);
bool ecu_realtime_group_supported(unsigned g) {
    return g<MS_REALTIME_GROUPS && (supported & (UINT64_C(1)<<g))!=0;
}
static float raw_value(const uint8_t *p,unsigned w,bool sign,bool little) {
    uint32_t n=0;
    for(unsigned i=0;i<w;i++) n=(n<<8)|p[little?w-1-i:i];
    /* Sign-extend without implementation-defined signed overflow/conversion. */
    int64_t v=n;
    if(sign && (n & (UINT32_C(1)<<(w*8-1)))) v-=INT64_C(1)<<(w*8);
    return (float)v;
}
static uint16_t u16(const uint8_t *p) { return (uint16_t)((p[0]<<8)|p[1]); }
static float s16(const uint8_t *p) { return raw_value(p,2,true,false); }
bool ecu_custom_set(unsigned i,const custom_sensor_cfg_t *c) {
    if(!c || i>=CUSTOM_SENSOR_COUNT || c->id>2047 || c->flags>7 ||
       (c->width!=1 && c->width!=2 && c->width!=4) ||
       (unsigned)c->offset+c->width>8 || !isfinite(c->multiplier) ||
       !isfinite(c->add) || fabsf(c->multiplier)>1000000.0f || fabsf(c->add)>1000000.0f ||
       ((c->flags&1) && c->multiplier==0)) return false;
    portENTER_CRITICAL(&mux);
    mappings[i]=*c;
    custom_dirty=true;
    custom_seen[i]=false;
    portEXIT_CRITICAL(&mux);
    return true;
}
bool ecu_custom_get(unsigned i,custom_sensor_cfg_t *out) {
    if(i>=CUSTOM_SENSOR_COUNT || !out) return false;
    portENTER_CRITICAL(&mux);
    *out=mappings[i];
    portEXIT_CRITICAL(&mux);
    if(!out->width) *out=(custom_sensor_cfg_t){.id=1535,.width=2,.multiplier=1};
    return true;
}
bool ecu_injection_events_set(float events) {
    if(!isfinite(events) || events<0 || events>24 || floorf(events)!=events) return false;
    portENTER_CRITICAL(&mux);
    injection_events=events;
    custom_dirty=true;
    portEXIT_CRITICAL(&mux);
    return true;
}
float ecu_injection_events_get(void) {
    portENTER_CRITICAL(&mux);
    float result=injection_events;
    portEXIT_CRITICAL(&mux);
    return result;
}
bool ecu_custom_take_pending(custom_sensor_cfg_t *slots,float *events) {
    portENTER_CRITICAL(&mux);
    bool pending=custom_dirty;
    if(pending){
        for(unsigned i=0;i<CUSTOM_SENSOR_COUNT;i++){
            slots[i]=mappings[i];
            if(!slots[i].width) slots[i]=(custom_sensor_cfg_t){.id=1535,.width=2,.multiplier=1};
        }
        *events=injection_events;
        custom_dirty=false;
    }
    portEXIT_CRITICAL(&mux);
    return pending;
}
void ecu_custom_retry(void) {
    portENTER_CRITICAL(&mux);custom_dirty=true;portEXIT_CRITICAL(&mux);
}
void ecu_data_init(void) {
    portENTER_CRITICAL(&mux);
    memset(&data,0,sizeof(data));
    memset(seen,0,sizeof(seen));
    memset(custom_seen,0,sizeof(custom_seen));
    rt_seen=0;
    portEXIT_CRITICAL(&mux);
}
bool ecu_data_decode(uint32_t id,const uint8_t *b,uint8_t len,uint32_t now) {
    if (!b || len>8 || id>2047) return false;
    bool accepted=false;
    portENTER_CRITICAL(&mux);
    if(len==8 && id>=DASH_CAN_BASE && id<=DASH_CAN_BASE+3) {
        unsigned g=id-DASH_CAN_BASE;
        switch(g) {
        case 0: data.map_kpa=s16(b)*0.1f; data.rpm=u16(b+2);
            data.coolant_f=s16(b+4)*0.1f; data.tps=s16(b+6)*0.1f; break;
        case 1: data.pw1=u16(b)*0.001f; data.pw2=u16(b+2)*0.001f;
            data.intake_air_f=s16(b+4)*0.1f; data.ignition_deg=s16(b+6)*0.1f; break;
        case 2: data.target_afr=b[0]*0.1f; data.afr=b[1]*0.1f;
            data.ego_correction=s16(b+2)*0.1f; break;
        case 3: data.battery_v=s16(b)*0.1f; data.knock_retard=b[6]*0.1f; break;
        }
        seen[g]=true; last[g]=now; accepted=true;
    }
    if(len==8 && id>=MS_REALTIME_BASE && ecu_realtime_group_supported(id-MS_REALTIME_BASE)) {
        unsigned g=id-MS_REALTIME_BASE;
        memcpy(data.realtime[g],b,8);
        rt_last[g]=now; rt_seen|=UINT64_C(1)<<g; accepted=true;
    }
    for(unsigned i=0;i<CUSTOM_SENSOR_COUNT;i++) {
        const custom_sensor_cfg_t *c=&mappings[i];
        if(!(c->flags&1) || c->id!=id || (unsigned)c->offset+c->width>len) continue;
        data.custom[i]=raw_value(b+c->offset,c->width,(c->flags&2)!=0,(c->flags&4)!=0)*c->multiplier+c->add;
        custom_seen[i]=true; custom_last[i]=now; accepted=true;
    }
    portEXIT_CRITICAL(&mux);
    return accepted;
}
float ecu_realtime_value(const ecu_data_t *d,unsigned g,unsigned offset,unsigned width,bool sign,float multiplier) {
    if(!d || g>=MS_REALTIME_GROUPS || (width!=1 && width!=2 && width!=4) ||
       offset>=8 || width>8-offset || !(d->realtime_fresh & (UINT64_C(1)<<g))) return NAN;
    return raw_value(d->realtime[g]+offset,width,sign,false)*multiplier;
}
static float prefer(float recent,float legacy) { return isfinite(recent)?recent:legacy; }
void ecu_data_snapshot(ecu_data_t *out,uint32_t now) {
    bool fresh[4];
    portENTER_CRITICAL(&mux);
    *out=data;
    out->injection_events=injection_events;
    for(unsigned i=0;i<4;i++) fresh[i]=seen[i] && (uint32_t)(now-last[i])<=DASH_CAN_TIMEOUT_MS;
    out->realtime_fresh=0;
    for(unsigned i=0;i<MS_REALTIME_GROUPS;i++) {
        if((rt_seen & (UINT64_C(1)<<i)) && (uint32_t)(now-rt_last[i])<=REALTIME_TIMEOUT_MS)
            out->realtime_fresh|=UINT64_C(1)<<i;
    }
    for(unsigned i=0;i<CUSTOM_SENSOR_COUNT;i++) {
        if(!custom_seen[i] || (uint32_t)(now-custom_last[i])>REALTIME_TIMEOUT_MS) out->custom[i]=NAN;
    }
    portEXIT_CRITICAL(&mux);
    out->ecu_connected=out->realtime_fresh || fresh[0] || fresh[1] || fresh[2] || fresh[3];
    out->oil_pressure_psi=out->custom[0];
    if(!fresh[0]) out->rpm=out->map_kpa=out->coolant_f=out->tps=NAN;
    if(!fresh[1]) out->pw1=out->pw2=out->intake_air_f=out->ignition_deg=NAN;
    if(!fresh[2]) out->target_afr=out->afr=out->ego_correction=NAN;
    if(!fresh[3]) out->battery_v=out->knock_retard=NAN;
    /* Prefer the full broadcast when both are enabled; legacy is a fallback. */
    #define RT(g,o,w,s,m) ecu_realtime_value(out,g,o,w,s,m)
    out->rpm=prefer(RT(0,6,2,false,1),out->rpm);
    out->pw1=prefer(RT(0,2,2,false,0.001f),out->pw1);
    out->pw2=prefer(RT(0,4,2,false,0.001f),out->pw2);
    out->ignition_deg=prefer(RT(1,0,2,true,0.1f),out->ignition_deg);
    out->target_afr=prefer(RT(1,4,1,false,0.1f),out->target_afr);
    out->map_kpa=prefer(RT(2,2,2,true,0.1f),out->map_kpa);
    out->intake_air_f=prefer(RT(2,4,2,true,0.1f),out->intake_air_f);
    out->coolant_f=prefer(RT(2,6,2,true,0.1f),out->coolant_f);
    out->tps=prefer(RT(3,0,2,true,0.1f),out->tps);
    out->battery_v=prefer(RT(3,2,2,true,0.1f),out->battery_v);
    out->afr=prefer(RT(3,4,2,true,0.1f),out->afr);
    out->ego_correction=prefer(RT(4,2,2,true,0.1f),out->ego_correction);
    out->knock_retard=prefer(RT(52,3,1,false,0.1f),out->knock_retard);
    float baro=RT(2,0,2,true,0.1f);
    if(!(out->realtime_fresh & (UINT64_C(1)<<2))) baro=DASH_BARO_KPA;
    if(baro<=0) baro=NAN;
    out->boost_psi=(out->map_kpa-baro)*0.14503774f;
    #undef RT
    if(out->afr<=0) out->afr=NAN;
    if(out->target_afr<=0) out->target_afr=NAN;
}

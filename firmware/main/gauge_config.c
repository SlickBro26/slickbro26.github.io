#include "gauge_config.h"
#include <math.h>
#include <string.h>
#include "nvs.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"

/* Stable channel IDs; append new entries only (stored in NVS and BLE). */
const gauge_channel_t gauge_channels[GAUGE_CHANNEL_COUNT] = {
    [0] = {"RPM","RPM",0.0f,7000.0f,100.0f},
    [1] = {"Boost","PSI",-15.0f,30.0f,1.0f},
    [2] = {"Coolant","F",100.0f,240.0f,5.0f},
    [3] = {"Oil pressure","PSI",0.0f,100.0f,5.0f},
    [4] = {"AFR","AFR",10.0f,20.0f,0.1f},
    [5] = {"Intake air","F",0.0f,200.0f,5.0f},
    [6] = {"Battery","V",8.0f,16.0f,0.1f},
    [7] = {"MAP","kPa",0.0f,300.0f,5.0f},
    [8] = {"Barometric","kPa",70.0f,110.0f,1.0f},
    [9] = {"Engine load","%",0.0f,250.0f,5.0f},
    [10] = {"TPS","%",0.0f,100.0f,5.0f},
    [11] = {"TPS rate","%/s",-200.0f,200.0f,10.0f},
    [12] = {"Target AFR","AFR",10.0f,20.0f,0.1f},
    [13] = {"AFR error","AFR",-5.0f,5.0f,0.1f},
    [14] = {"Ignition timing","deg",-10.0f,60.0f,1.0f},
    [15] = {"Dwell","ms",0.0f,10.0f,0.1f},
    [16] = {"Injector PW 1","ms",0.0f,25.0f,0.5f},
    [17] = {"Injector PW 2","ms",0.0f,25.0f,0.5f},
    [18] = {"Injector duty","%",0.0f,100.0f,5.0f},
    [19] = {"Fuel pressure","PSI",0.0f,100.0f,5.0f},
    [20] = {"Oil temperature","F",0.0f,300.0f,5.0f},
    [21] = {"Idle duty","%",0.0f,100.0f,5.0f},
    [22] = {"Idle steps","steps",0.0f,255.0f,5.0f},
    [23] = {"Warmup enrich","%",0.0f,200.0f,5.0f},
    [24] = {"Afterstart enrich","%",0.0f,200.0f,5.0f},
    [25] = {"Accel enrich","%",0.0f,200.0f,5.0f},
    [26] = {"EGO correction","%",50.0f,150.0f,5.0f},
    [27] = {"Fuel correction","%",50.0f,150.0f,5.0f},
    [28] = {"Boost target","PSI",-15.0f,30.0f,1.0f},
    [29] = {"Boost duty","%",0.0f,100.0f,5.0f},
    [30] = {"Boost error","PSI",-30.0f,30.0f,1.0f},
    [31] = {"Sync loss count","",0.0f,100.0f,1.0f},
    [32] = {"Sync loss reason","",0.0f,255.0f,1.0f},
    [33] = {"Engine status","",0.0f,255.0f,1.0f},
    [34] = {"Sensor ADC 1","V",0.0f,5.0f,0.1f},
    [35] = {"Sensor ADC 2","V",0.0f,5.0f,0.1f},
    [36] = {"Sensor ADC 3","V",0.0f,5.0f,0.1f},
    [37] = {"Sensor ADC 4","V",0.0f,5.0f,0.1f},
    [38] = {"Spare output 1","",0.0f,1.0f,1.0f},
    [39] = {"Spare output 2","",0.0f,1.0f,1.0f},
    [40] = {"Knock retard","deg",0.0f,20.0f,1.0f},
    [41] = {"MAT correction","%",50.0f,150.0f,5.0f},
    [42] = {"Air density corr","%",50.0f,150.0f,5.0f},
    [43] = {"Methanol pressure","PSI",0.0f,300.0f,5.0f},
    [44] = {"Custom 1","",0.0f,100.0f,1.0f},
    [45] = {"Custom 2","",0.0f,100.0f,1.0f},
    [46] = {"Custom 3","",0.0f,100.0f,1.0f},
    [47] = {"Custom 4","",0.0f,100.0f,1.0f},
    [48] = {"ECU uptime","s",0.0f,3600.0f,1.0f},
    [49] = {"Injector status","",0.0f,255.0f,1.0f},
    [50] = {"Target AFR 2","AFR",10.0f,20.0f,0.1f},
    [51] = {"AFR 2","AFR",10.0f,20.0f,0.1f},
    [52] = {"Knock input","%",0.0f,200.0f,5.0f},
    [53] = {"EGO correction 2","%",0.0f,200.0f,5.0f},
    [54] = {"TPS fuel cut","%",0.0f,200.0f,5.0f},
    [55] = {"Baro correction","%",0.0f,200.0f,5.0f},
    [56] = {"VE 1","%",0.0f,200.0f,5.0f},
    [57] = {"VE 2","%",0.0f,200.0f,5.0f},
    [58] = {"Cold advance","deg",-30.0f,60.0f,1.0f},
    [59] = {"MAP rate","kPa/s",-500.0f,500.0f,10.0f},
    [60] = {"RPM rate","RPM/s",-10000.0f,10000.0f,100.0f},
    [61] = {"MAF load","%",0.0f,200.0f,5.0f},
    [62] = {"Flex fuel correction","%",0.0f,200.0f,5.0f},
    [63] = {"MAF (650 g/s)","g/s",0.0f,650.0f,1.0f},
    [64] = {"O2 voltage 1","V",0.0f,5.0f,0.1f},
    [65] = {"O2 voltage 2","V",0.0f,5.0f,0.1f},
    [66] = {"Trailing dwell","ms",0.0f,25.0f,0.1f},
    [67] = {"ECU status1","",0.0f,255.0f,1.0f},
    [68] = {"ECU status2","",0.0f,255.0f,1.0f},
    [69] = {"ECU status3","",0.0f,255.0f,1.0f},
    [70] = {"ECU status4","",0.0f,255.0f,1.0f},
    [71] = {"ECU status5","",-32768.0f,32767.0f,1.0f},
    [72] = {"Fuel load 2","%",0.0f,200.0f,5.0f},
    [73] = {"Ignition load 1","%",0.0f,200.0f,5.0f},
    [74] = {"Ignition load 2","%",0.0f,200.0f,5.0f},
    [75] = {"Estimated air temp","F",0.0f,250.0f,5.0f},
    [76] = {"Wall fuel 1","us",-10000.0f,10000.0f,10.0f},
    [77] = {"Wall fuel 2","us",-10000.0f,10000.0f,10.0f},
    [78] = {"GPIO ADC 0 raw","raw",0.0f,1023.0f,1.0f},
    [79] = {"GPIO ADC 1 raw","raw",0.0f,1023.0f,1.0f},
    [80] = {"GPIO ADC 2 raw","raw",0.0f,1023.0f,1.0f},
    [81] = {"GPIO ADC 3 raw","raw",0.0f,1023.0f,1.0f},
    [82] = {"GPIO ADC 4 raw","raw",0.0f,1023.0f,1.0f},
    [83] = {"GPIO ADC 5 raw","raw",0.0f,1023.0f,1.0f},
    [84] = {"GPIO ADC 6 raw","raw",0.0f,1023.0f,1.0f},
    [85] = {"GPIO ADC 7 raw","raw",0.0f,1023.0f,1.0f},
    [86] = {"ADC 6 raw","raw",0.0f,1023.0f,1.0f},
    [87] = {"ADC 7 raw","raw",0.0f,1023.0f,1.0f},
    [88] = {"MAF voltage","V",0.0f,5.0f,0.1f},
    [89] = {"Seq PW 1","ms",0.0f,25.0f,0.1f},
    [90] = {"Seq PW 2","ms",0.0f,25.0f,0.1f},
    [91] = {"Seq PW 3","ms",0.0f,25.0f,0.1f},
    [92] = {"Seq PW 4","ms",0.0f,25.0f,0.1f},
    [93] = {"Nitrous add fuel","ms",0.0f,25.0f,0.1f},
    [94] = {"Nitrous retard","deg",-30.0f,60.0f,1.0f},
    [95] = {"CAN PWM period 1","",0.0f,32767.0f,10.0f},
    [96] = {"CAN PWM period 2","",0.0f,32767.0f,10.0f},
    [97] = {"CAN PWM period 3","",0.0f,32767.0f,10.0f},
    [98] = {"CAN PWM period 4","",0.0f,32767.0f,10.0f},
    [99] = {"Idle target RPM","RPM",0.0f,7000.0f,100.0f},
    [100] = {"TPS ADC raw","",0.0f,1023.0f,1.0f},
    [101] = {"EAE load","%",0.0f,200.0f,5.0f},
    [102] = {"AFR load","%",0.0f,200.0f,5.0f},
    [103] = {"EAE correction 1","%",0.0f,200.0f,5.0f},
    [104] = {"EAE correction 2","%",0.0f,200.0f,5.0f},
    [105] = {"Timing error","%",0.0f,200.0f,5.0f},
    [106] = {"Injection timing 1","deg",-30.0f,60.0f,1.0f},
    [107] = {"Injection timing 2","deg",-30.0f,60.0f,1.0f},
    [108] = {"Ethanol content","%",0.0f,200.0f,5.0f},
    [109] = {"CPU porta","",0.0f,255.0f,1.0f},
    [110] = {"CPU portb","",0.0f,255.0f,1.0f},
    [111] = {"CPU porte","",0.0f,255.0f,1.0f},
    [112] = {"CPU portmj","",0.0f,255.0f,1.0f},
    [113] = {"CPU portt","",0.0f,255.0f,1.0f},
    [114] = {"CAN port 1 bits","",0.0f,255.0f,1.0f},
    [115] = {"CAN port 2 bits","",0.0f,255.0f,1.0f},
    [116] = {"CAN port 3 bits","",0.0f,255.0f,1.0f},
    [117] = {"ECU loop time","us",0.0f,10000.0f,10.0f},
    [118] = {"Base advance","deg",-30.0f,60.0f,1.0f},
    [119] = {"Idle advance corr","deg",-30.0f,60.0f,1.0f},
    [120] = {"MAT retard","deg",-30.0f,60.0f,1.0f},
    [121] = {"Flex advance","deg",-30.0f,60.0f,1.0f},
    [122] = {"Timing table 1","deg",-30.0f,60.0f,1.0f},
    [123] = {"Timing table 2","deg",-30.0f,60.0f,1.0f},
    [124] = {"Timing table 3","deg",-30.0f,60.0f,1.0f},
    [125] = {"Rev limiter retard","deg",-30.0f,60.0f,1.0f},
    [126] = {"External advance","deg",-30.0f,60.0f,1.0f},
    [127] = {"Injector deadtime","ms",0.0f,25.0f,0.1f},
    [128] = {"Idle raw","raw",0.0f,255.0f,1.0f},
    [129] = {"Boost target abs","kPa",0.0f,300.0f,5.0f},
};

gauge_config_t gauge_settings[GAUGE_SLOTS];
static portMUX_TYPE config_mux=portMUX_INITIALIZER_UNLOCKED;
static bool config_dirty;
static uint32_t extra_dirty;

void gauge_config_defaults(uint8_t channel,gauge_config_t *c)
{
    if(channel>=GAUGE_CHANNEL_COUNT || !c)return;
    const gauge_channel_t *g = &gauge_channels[channel];
    *c = (gauge_config_t){.channel=channel,.normal_color=(channel==1||channel==4)?1:0,
        .warn_low_color=0,.danger_low_color=5,.warn_high_color=6,.danger_high_color=3,.min_value=g->min_value,.max_value=g->max_value,
        .warn_low=g->min_value+(g->max_value-g->min_value)*0.15f,
        .danger_low=g->min_value+(g->max_value-g->min_value)*0.05f,
        .warn_high=g->min_value+(g->max_value-g->min_value)*0.8f,
        .danger_high=g->min_value+(g->max_value-g->min_value)*0.95f,
        .low_enabled=false,.high_enabled=false};
}

void gauge_config_reset_slot(int slot) {
    if(slot>=0 && slot<GAUGE_SLOTS)gauge_config_defaults((uint8_t)slot,&gauge_settings[slot]);
}

void gauge_config_get(unsigned slot,gauge_config_t *out)
{
    if(slot>=GAUGE_SLOTS || !out)return;
    portENTER_CRITICAL(&config_mux);*out=gauge_settings[slot];portEXIT_CRITICAL(&config_mux);
}
void gauge_config_set(unsigned slot,const gauge_config_t *in)
{
    if(slot>=GAUGE_SLOTS || !in)return;
    portENTER_CRITICAL(&config_mux);gauge_settings[slot]=*in;
    if(slot<DASH_LEGACY_SLOTS)config_dirty=true;else extra_dirty|=1u<<slot;portEXIT_CRITICAL(&config_mux);
}
bool gauge_config_take_snapshot(gauge_config_t *snapshot) {
    portENTER_CRITICAL(&config_mux);
    bool pending=config_dirty;
    memcpy(snapshot,gauge_settings,DASH_LEGACY_SLOTS*sizeof(gauge_config_t));config_dirty=false;
    portEXIT_CRITICAL(&config_mux);
    return pending;
}
void gauge_config_retry(void) {
    portENTER_CRITICAL(&config_mux);config_dirty=true;portEXIT_CRITICAL(&config_mux);
}
bool gauge_config_store_snapshot(const gauge_config_t *snapshot) {
    nvs_handle_t handle;
    bool ok=false;
    if(nvs_open("dash_gauges",NVS_READWRITE,&handle)==ESP_OK) {
        ok=nvs_set_blob(handle,"slots_v3",snapshot,DASH_LEGACY_SLOTS*sizeof(gauge_config_t))==ESP_OK && nvs_commit(handle)==ESP_OK;
        nvs_close(handle);
    }
    return ok;
}
bool gauge_config_save(void) {
    gauge_config_t snapshot[DASH_LEGACY_SLOTS];
    if(!gauge_config_take_snapshot(snapshot))return true;
    bool ok=gauge_config_store_snapshot(snapshot);
    if(!ok)gauge_config_retry();
    return ok;
}
bool gauge_config_valid(const gauge_config_t *c) {
        if(!c)return false;
        if(c->channel>=GAUGE_CHANNEL_COUNT || c->normal_color>=16 || c->warn_low_color>=16 ||
           c->danger_low_color>=16 || c->warn_high_color>=16 || c->danger_high_color>=16 ||
           !isfinite(c->min_value) || !isfinite(c->max_value) || c->max_value<=c->min_value ||
           !isfinite(c->warn_low) || !isfinite(c->danger_low) || !isfinite(c->warn_high) ||
           !isfinite(c->danger_high) || c->alternate_unit>1 ||
           (c->alternate_unit && !gauge_has_alternate(c->channel)))return false;
    return true;
}
bool gauge_config_snapshot_valid(const gauge_config_t *slots) {
    for(unsigned i=0;i<DASH_LEGACY_SLOTS;i++)if(!gauge_config_valid(&slots[i]))return false;
    return true;
}
bool gauge_config_take_extra(unsigned slot,gauge_config_t *out) {
    if(slot<DASH_LEGACY_SLOTS||slot>=GAUGE_SLOTS||!out)return false;
    portENTER_CRITICAL(&config_mux);
    *out=gauge_settings[slot];
    bool pending=(extra_dirty&(1u<<slot))!=0;extra_dirty&=~(1u<<slot);
    portEXIT_CRITICAL(&config_mux);return pending;
}
void gauge_config_retry_extra(unsigned slot) {
    if(slot<DASH_LEGACY_SLOTS||slot>=GAUGE_SLOTS)return;
    portENTER_CRITICAL(&config_mux);extra_dirty|=1u<<slot;portEXIT_CRITICAL(&config_mux);
}
void gauge_config_restore_extra(unsigned slot,const gauge_config_t *cfg) {
    if(slot<DASH_LEGACY_SLOTS||slot>=GAUGE_SLOTS||!gauge_config_valid(cfg))return;
    portENTER_CRITICAL(&config_mux);gauge_settings[slot]=*cfg;extra_dirty&=~(1u<<slot);portEXIT_CRITICAL(&config_mux);
}

typedef struct {
    uint8_t channel;
    uint8_t normal_color, warning_color, danger_color;
    float min_value, max_value;
    float warn_low, danger_low, warn_high, danger_high;
    bool low_enabled, high_enabled;
} legacy_gauge_config_t;

void gauge_config_init(void)
{
    for (int i=0;i<GAUGE_SLOTS;i++) gauge_config_reset_slot(i);
    config_dirty=false;extra_dirty=0;
    esp_err_t err=nvs_flash_init();
    if (err==ESP_ERR_NVS_NO_FREE_PAGES || err==ESP_ERR_NVS_NEW_VERSION_FOUND) {
        /* Never erase unrelated NVS content just to initialize dash settings. */
        return;
    }
    if (err!=ESP_OK) return;
    nvs_handle_t handle;
    if (nvs_open("dash_gauges",NVS_READONLY,&handle)!=ESP_OK) return;
    gauge_config_t stored[DASH_LEGACY_SLOTS];
    size_t length=sizeof(stored);
    bool old_v2 = false;
    esp_err_t read_err = nvs_get_blob(handle,"slots_v3",stored,&length);
    if (read_err != ESP_OK || length != sizeof(stored)) {
        length = sizeof(stored);
        read_err = nvs_get_blob(handle,"slots_v2",stored,&length);
        old_v2 = true;
    }
    if (read_err==ESP_OK && length==sizeof(stored)) {
        for(int i=0;i<DASH_LEGACY_SLOTS;i++) {
            gauge_config_t *c=&stored[i];
            if(c->channel>=GAUGE_CHANNEL_COUNT || c->normal_color>=16 || c->warn_low_color>=16 || c->danger_low_color>=16 || c->warn_high_color>=16 || c->danger_high_color>=16 ||
               !isfinite(c->min_value) || !isfinite(c->max_value) || c->max_value<=c->min_value ||
               !isfinite(c->warn_low) || !isfinite(c->danger_low) || !isfinite(c->warn_high) || !isfinite(c->danger_high)) continue;
            if (old_v2 || c->alternate_unit > 1 || !gauge_has_alternate(c->channel)) c->alternate_unit=0;
            gauge_settings[i]=*c;
        }
    }
    else {
        legacy_gauge_config_t old[DASH_LEGACY_SLOTS];
        size_t old_length = sizeof(old);
        if (nvs_get_blob(handle, "slots_v1", old, &old_length) == ESP_OK && old_length == sizeof(old)) {
            for (int i = 0; i < DASH_LEGACY_SLOTS; ++i) {
                const legacy_gauge_config_t *o = &old[i];
                if (o->channel >= GAUGE_CHANNEL_COUNT || o->normal_color >= 8 ||
                    o->warning_color >= 8 || o->danger_color >= 8 ||
                    !isfinite(o->min_value) || !isfinite(o->max_value) || o->max_value <= o->min_value ||
                    !isfinite(o->warn_low) || !isfinite(o->danger_low) ||
                    !isfinite(o->warn_high) || !isfinite(o->danger_high)) continue;
                gauge_config_t *c = &gauge_settings[i];
                c->channel=o->channel; c->normal_color=o->normal_color;
                c->warn_low_color=o->warning_color; c->warn_high_color=o->warning_color;
                c->danger_low_color=o->danger_color; c->danger_high_color=o->danger_color;
                c->min_value=o->min_value; c->max_value=o->max_value;
                c->warn_low=o->warn_low; c->danger_low=o->danger_low;
                c->warn_high=o->warn_high; c->danger_high=o->danger_high;
                c->low_enabled=o->low_enabled; c->high_enabled=o->high_enabled;
            }
        }
    }
    nvs_close(handle);
}

typedef struct {
    uint8_t group, offset, width, is_signed;
    float multiplier;
} realtime_field_t;
#include "realtime_fields.inc"

float gauge_channel_read(uint8_t channel,const ecu_data_t *d)
{
    if(!d || channel>=GAUGE_CHANNEL_COUNT) return NAN;
    switch(channel) {
        case 0:return d->rpm; case 1:return d->boost_psi;
        case 2:return d->coolant_f; case 3:return d->custom[0];
        case 4:return d->afr; case 5:return d->intake_air_f;
        case 6:return d->battery_v; case 7:return d->map_kpa;
        case 10:return d->tps; case 12:return d->target_afr;
        case 13:return d->afr-d->target_afr; case 14:return d->ignition_deg;
        case 16:return d->pw1; case 17:return d->pw2;
        case 18: /* Only calculate when injection configuration is known. */
            if(d->injection_events<=0) return NAN;
            return d->rpm*d->pw1*d->injection_events/1200.0f;
        case 19:return d->custom[1];
        case 20:return d->custom[2];
        case 21:return ecu_realtime_value(d,6,6,2,true,0.392f); /* PWM idle mode only. */
        case 22:return ecu_realtime_value(d,6,6,2,true,1); /* Stepper mode only. */
        case 26:return d->ego_correction;
        case 28: { /* Published boost target is absolute pressure. */
            float target=ecu_realtime_value(d,17,0,2,true,0.1f);
            float baro=ecu_realtime_value(d,2,0,2,true,0.1f);
            return target>0 && baro>0 ? (target-baro)*0.14503774f : NAN;
        }
        case 30: {
            float target=ecu_realtime_value(d,17,0,2,true,0.1f);
            return target>0 ? (d->map_kpa-target)*0.14503774f : NAN;
        }
        case 34:case 35:case 36:case 37:return d->custom[4+channel-34];
        case 40:return d->knock_retard;
        case 43:return d->custom[3];
        case 44:case 45:case 46:case 47:return d->custom[8+channel-44];
        default:break;
    }
    const realtime_field_t *f=&realtime_fields[channel];
    if(!f->width) return NAN;
    float v=ecu_realtime_value(d,f->group,f->offset,f->width,f->is_signed!=0,f->multiplier);
    /* No valid AFR target/readout of zero. */
    if(f->group==1 && f->offset==5 && v<=0) return NAN;
    if(f->group==3 && f->offset==6 && v<=0) return NAN;
    return v;
}

/* Native channel units remain unchanged in the CAN decoder. */
bool gauge_has_alternate(uint8_t channel) {
    if (channel >= GAUGE_CHANNEL_COUNT) return false;
    const char *u=gauge_channels[channel].unit;
    return !strcmp(u,"F") || !strcmp(u,"PSI") || !strcmp(u,"kPa");
}
const char *gauge_unit(const gauge_config_t *c) {
    const char *u=gauge_channels[c->channel].unit;
    if (!c->alternate_unit) return u;
    if (!strcmp(u,"F")) return "C";
    if (!strcmp(u,"PSI")) return "kPa";
    if (!strcmp(u,"kPa")) return "PSI";
    return u;
}
float gauge_convert(const gauge_config_t *c,float v) {
    if (!c->alternate_unit) return v;
    const char *u=gauge_channels[c->channel].unit;
    if (!strcmp(u,"F")) return (v-32.0f)*5.0f/9.0f;
    if (!strcmp(u,"PSI")) return v*6.894757293f;
    if (!strcmp(u,"kPa")) return v/6.894757293f;
    return v;
}
float gauge_step(const gauge_config_t *c) {
    if (gauge_has_alternate(c->channel)) return !strcmp(gauge_unit(c),"PSI") ? 0.1f : 1.0f;
    return gauge_channels[c->channel].step;
}
void gauge_set_unit(gauge_config_t *c,uint8_t alternate) {
    if (!gauge_has_alternate(c->channel) || alternate>1 || alternate==c->alternate_unit) return;
    float *fields[]={&c->min_value,&c->max_value,&c->warn_low,&c->danger_low,&c->warn_high,&c->danger_high};
    const char *u=gauge_channels[c->channel].unit;
    for (int i=0;i<6;i++) {
        float v=*fields[i];
        if (alternate) { gauge_config_t temp=*c; temp.alternate_unit=1; v=gauge_convert(&temp,v); }
        else if (!strcmp(u,"F")) v=v*9.0f/5.0f+32.0f;
        else if (!strcmp(u,"PSI")) v/=6.894757293f;
        else if (!strcmp(u,"kPa")) v*=6.894757293f;
        *fields[i]=v;
    }
    c->alternate_unit=alternate;
}

void dash_preview_capture(dash_preview_t *out,const ecu_data_t *data) {
    for(unsigned i=0;i<GAUGE_CHANNEL_COUNT;i++){
        float value=data && !data->data_is_simulated?gauge_channel_read((uint8_t)i,data):NAN;
        out->values[i]=isfinite(value)?value:NAN;
    }
}
unsigned dash_preview_pack(const dash_preview_t *snapshot,unsigned block,uint8_t *out) {
    if(block>=DASH_PREVIEW_BLOCK_COUNT)return 0;
    unsigned start=block*DASH_PREVIEW_BLOCK_CHANNELS,count=GAUGE_CHANNEL_COUNT-start;
    if(count>DASH_PREVIEW_BLOCK_CHANNELS)count=DASH_PREVIEW_BLOCK_CHANNELS;
    out[0]=1;out[1]=(uint8_t)block;out[2]=(uint8_t)count;
    /* ESP32 and the host test target use little-endian IEEE float32. */
    for(unsigned i=0;i<count;i++)memcpy(out+3+4*i,&snapshot->values[start+i],4);
    return 3+4*count;
}
